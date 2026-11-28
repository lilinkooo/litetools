#include "plugin/plugin_manager.h"

#include "log/logger.h"
#include "plugin/page_registry.h"

#include "litetools/plugin/IBackgroundService.h"
#include "litetools/plugin/IPlugin.h"
#include "litetools/plugin/IPageProvider.h"
#include "litetools/plugin/ISettingsPageProvider.h"
#include "litetools/plugin/plugin_version.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QLibrary>
#include <QPluginLoader>
#include <QQueue>
#include <QSet>

#include <utility>

namespace litetools {
namespace {

const QString kLogCategory = QStringLiteral("lt.plugin.loader");

/*!
    收集候选动态库。

    两种目录布局都支持（ADR-0002 §4）：
      · 扁平：plugins/foo.dll
      · 子目录：plugins/foo/foo.dll

    用 QLibrary::isLibrary() 判断，不靠文件名猜扩展名（Windows .dll / Linux .so）。
*/
QStringList collectCandidateFiles(const QString& directory)
{
    QStringList candidates;

    const QDir root(directory);
    if (!root.exists()) {
        return candidates;
    }

    const QFileInfoList entries = root.entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);

    for (const QFileInfo& entry : entries) {
        if (entry.isFile()) {
            if (QLibrary::isLibrary(entry.absoluteFilePath())) {
                candidates.append(entry.absoluteFilePath());
            }
            continue;
        }

        if (!entry.isDir()) {
            continue;
        }

        const QDir subDirectory(entry.absoluteFilePath());
        const QFileInfoList subEntries = subDirectory.entryInfoList(
            QDir::Files | QDir::NoDotAndDotDot, QDir::Name);
        for (const QFileInfo& subEntry : subEntries) {
            if (QLibrary::isLibrary(subEntry.absoluteFilePath())) {
                candidates.append(subEntry.absoluteFilePath());
            }
        }
    }

    return candidates;
}

//! 一个通过元数据校验的候选（loader 暂存，加载阶段再 instance()）
struct Candidate
{
    QString filePath;
    plugin::PluginMetadata metadata;
    std::unique_ptr<QPluginLoader> loader;
};

} // namespace

PluginManager::PluginManager(QString pluginDirectory, QObject* parent)
    : QObject(parent)
    , m_pluginDirectory(std::move(pluginDirectory))
{
}

PluginManager::~PluginManager()
{
    unloadAll();
}

PluginManager::ScanSummary PluginManager::scanAndLoad()
{
    unloadAll();
    m_errors.clear();

    ScanSummary summary;

    QStringList candidateFiles = collectCandidateFiles(m_pluginDirectory);
    summary.candidates = candidateFiles.size();

    if (candidateFiles.isEmpty()) {
        logInfo(kLogCategory,
                QStringLiteral("插件目录中没有候选文件：%1").arg(m_pluginDirectory));
        return summary;
    }

    // ---------------------------------------------------------------- 元数据
    std::vector<Candidate> candidates;
    QMap<QString, int> acceptedById; // id -> candidates 下标

    for (const QString& filePath : candidateFiles) {
        auto loader = std::make_unique<QPluginLoader>(filePath);
        const QJsonObject metadataRoot = loader->metaData();

        if (metadataRoot.isEmpty()) {
            reject(filePath, QString(),
                   QStringLiteral("无法读取插件静态元数据（可能不是 Qt 插件）"));
            continue;
        }

        const QString iid = metadataRoot.value(QStringLiteral("IID")).toString();
        if (iid != QLatin1String(LT_PLUGIN_IID)) {
            reject(filePath, QString(),
                   QStringLiteral("IID 不匹配：期望 %1，实际 %2")
                       .arg(QString::fromLatin1(LT_PLUGIN_IID),
                            iid.isEmpty() ? QStringLiteral("<空>") : iid));
            continue;
        }

        plugin::PluginMetadata metadata = plugin::PluginMetadata::fromJson(
            metadataRoot.value(QStringLiteral("MetaData")).toObject());

        if (!metadata.isValid()) {
            reject(filePath, metadata.id,
                   QStringLiteral("元数据不完整：id / name / version 不能为空"));
            continue;
        }

        if (metadata.apiVersion != LT_PLUGIN_API_VERSION) {
            reject(filePath, metadata.id,
                   QStringLiteral("apiVersion 不匹配：宿主 %1，插件 %2")
                       .arg(LT_PLUGIN_API_VERSION)
                       .arg(metadata.apiVersion));
            continue;
        }

        if (acceptedById.contains(metadata.id)) {
            reject(filePath, metadata.id,
                   QStringLiteral("插件 id 重复，已被 %1 占用")
                       .arg(candidates.at(acceptedById.value(metadata.id)).filePath));
            continue;
        }

        Candidate candidate;
        candidate.filePath = filePath;
        candidate.metadata = metadata;
        candidate.loader = std::move(loader);

        acceptedById.insert(metadata.id, static_cast<int>(candidates.size()));
        candidates.push_back(std::move(candidate));
    }

    // ---------------------------------------------------------------- 依赖
    // 重复直到稳定：A 依赖 B、B 又缺依赖时，A 也要一起被拒绝
    bool changed = true;
    while (changed) {
        changed = false;
        for (auto it = acceptedById.begin(); it != acceptedById.end();) {
            const Candidate& candidate = candidates.at(it.value());
            QString missingId;
            for (const QString& dependency : candidate.metadata.dependencies) {
                if (!acceptedById.contains(dependency)) {
                    missingId = dependency;
                    break;
                }
            }

            if (missingId.isEmpty()) {
                ++it;
                continue;
            }

            reject(candidate.filePath, candidate.metadata.id,
                   QStringLiteral("缺少依赖插件：%1").arg(missingId));
            it = acceptedById.erase(it);
            changed = true;
        }
    }

    // ---------------------------------------------------------------- 拓扑排序
    // 用 Kahn 算法：剩余入度不为 0 的节点处于环中
    QMap<QString, int> inDegree;
    QMap<QString, QStringList> dependents; // 依赖 -> 依赖它的插件
    for (auto it = acceptedById.constBegin(); it != acceptedById.constEnd(); ++it) {
        const Candidate& candidate = candidates.at(it.value());
        inDegree.insert(it.key(), candidate.metadata.dependencies.size());
        for (const QString& dependency : candidate.metadata.dependencies) {
            dependents[dependency].append(it.key());
        }
    }

    QQueue<QString> ready;
    for (auto it = inDegree.constBegin(); it != inDegree.constEnd(); ++it) {
        if (it.value() == 0) {
            ready.enqueue(it.key());
        }
    }

    QStringList loadOrder;
    while (!ready.isEmpty()) {
        const QString id = ready.dequeue();
        loadOrder.append(id);

        const QStringList children = dependents.value(id);
        for (const QString& child : children) {
            const int remaining = inDegree.value(child) - 1;
            inDegree.insert(child, remaining);
            if (remaining == 0) {
                ready.enqueue(child);
            }
        }
    }

    QSet<QString> ordered;
    for (const QString& id : loadOrder) {
        ordered.insert(id);
    }
    for (auto it = acceptedById.constBegin(); it != acceptedById.constEnd(); ++it) {
        if (!ordered.contains(it.key())) {
            reject(candidates.at(it.value()).filePath, it.key(),
                   QStringLiteral("依赖关系存在环，无法确定加载顺序"));
        }
    }

    // ---------------------------------------------------------------- 实例化
    for (const QString& id : loadOrder) {
        const int index = acceptedById.value(id);
        Candidate& candidate = candidates.at(index);

        Entry entry;
        entry.descriptor.filePath = candidate.filePath;
        entry.descriptor.id = id;
        entry.descriptor.metadata = candidate.metadata;
        entry.loader = std::move(candidate.loader);

#ifndef Q_OS_WIN
        // Linux：dlclose 会触发静态对象/TLS 析构，历史上有崩溃案例；
        // 保持库映射直到进程退出，禁用只做逻辑停用（步骤 7）。
        entry.loader->setLoadHints(QLibrary::PreventUnloadHint);
#endif

        QObject* instance = entry.loader->instance();
        if (instance == nullptr) {
            reject(candidate.filePath, id,
                   QStringLiteral("实例化失败：%1").arg(entry.loader->errorString()));
            continue;
        }

        auto* plugin = qobject_cast<plugin::IPlugin*>(instance);
        if (plugin == nullptr) {
            reject(candidate.filePath, id,
                   QStringLiteral("插件根对象未实现 IPlugin 接口"));
            entry.loader->unload();
            continue;
        }

        // 运行期元数据与静态元数据不一致通常意味着版本错配，记录但不阻断
        if (plugin->metadata().id != id) {
            logWarn(kLogCategory,
                    QStringLiteral("%1 的静态元数据 id（%2）与运行期 metadata() 不一致")
                        .arg(candidate.filePath, id));
        }

        entry.descriptor.instance = instance;
        entry.descriptor.state = PluginState::Loaded;
        entry.plugin = plugin;

        if (qobject_cast<plugin::IPageProvider*>(instance) != nullptr) {
            entry.descriptor.capabilities.append(QStringLiteral("pages"));
        }
        if (qobject_cast<plugin::ISettingsPageProvider*>(instance) != nullptr) {
            entry.descriptor.capabilities.append(QStringLiteral("settings"));
        }
        if (qobject_cast<plugin::IBackgroundService*>(instance) != nullptr) {
            entry.descriptor.capabilities.append(QStringLiteral("background"));
        }

        m_indexById.insert(id, static_cast<int>(m_entries.size()));
        m_entries.push_back(std::move(entry));

        ++summary.loaded;
        emit pluginLoaded(id);

        logInfo(kLogCategory,
                QStringLiteral("已加载插件：%1（%2）v%3，文件 %4")
                    .arg(candidate.metadata.name,
                         id,
                         candidate.metadata.version,
                         QDir::toNativeSeparators(candidate.filePath)));
    }

    summary.rejected = m_errors.size();
    return summary;
}

void PluginManager::setHostContextFactory(HostContextFactory factory)
{
    m_contextFactory = std::move(factory);
}

void PluginManager::setPageRegistry(PageRegistry* registry)
{
    m_pageRegistry = registry;
}

PluginManager::ActivationSummary PluginManager::initializeAndActivate()
{
    ActivationSummary summary;

    if (!m_contextFactory) {
        logError(kLogCategory,
                 QStringLiteral("未设置宿主上下文工厂，插件无法初始化。"));
        return summary;
    }

    for (Entry& entry : m_entries) {
        if (entry.descriptor.state != PluginState::Loaded || entry.plugin == nullptr) {
            continue;
        }

        entry.context = m_contextFactory(entry.descriptor.id);
        QString error;
        if (!entry.plugin->initialize(entry.context.get(), &error)) {
            logWarn(kLogCategory,
                    QStringLiteral("插件初始化失败：%1（%2）")
                        .arg(entry.descriptor.id, error));
            // 契约：initialize 失败时宿主立即 shutdown，并在之后丢弃该插件
            entry.plugin->shutdown();
            entry.context.reset();
            entry.descriptor.state = PluginState::Failed;
            entry.descriptor.errorMessage = error;
            ++summary.failed;
            continue;
        }

        entry.descriptor.state = PluginState::Initialized;
        entry.plugin->activate();
        entry.descriptor.state = PluginState::Active;
        ++summary.initialized;

        if (m_pageRegistry != nullptr) {
            auto* provider = qobject_cast<plugin::IPageProvider*>(entry.descriptor.instance);
            if (provider != nullptr) {
                const int before = m_pageRegistry->pages().size();
                m_pageRegistry->registerProvider(entry.descriptor.id, provider);
                summary.pages += m_pageRegistry->pages().size() - before;
            }
        }

        emit pluginInitialized(entry.descriptor.id);

        logInfo(kLogCategory,
                QStringLiteral("插件已激活：%1（%2），页面插件：%3")
                    .arg(entry.descriptor.metadata.name,
                         entry.descriptor.id,
                         m_pageRegistry != nullptr ? QStringLiteral("是") : QStringLiteral("否")));
    }

    return summary;
}

void PluginManager::shutdownAll()
{
    for (auto it = m_entries.rbegin(); it != m_entries.rend(); ++it) {
        Entry& entry = *it;
        if (entry.plugin == nullptr) {
            continue;
        }

        if (entry.descriptor.state == PluginState::Active) {
            entry.plugin->deactivate();
            entry.descriptor.state = PluginState::Deactivated;
            emit pluginDeactivated(entry.descriptor.id);
        }

        if (entry.descriptor.state == PluginState::Initialized
            || entry.descriptor.state == PluginState::Deactivated) {
            if (m_pageRegistry != nullptr) {
                m_pageRegistry->unregisterPlugin(entry.descriptor.id);
            }
            entry.plugin->shutdown();
            entry.context.reset();
            entry.descriptor.state = PluginState::Loaded;
        }
    }
}

void PluginManager::unloadAll()
{
    shutdownAll();

    for (auto it = m_entries.rbegin(); it != m_entries.rend(); ++it) {
        Entry& entry = *it;

        entry.descriptor.instance = nullptr;
        entry.plugin = nullptr;
        if (!entry.loader) {
            continue;
        }

#ifdef Q_OS_WIN
        if (!entry.loader->unload()) {
            logWarn(kLogCategory,
                    QStringLiteral("卸载插件失败：%1（%2）")
                        .arg(entry.descriptor.id, entry.loader->errorString()));
        }
#endif
        // Linux 由 PreventUnloadHint 保证库不被卸载，随进程退出释放
    }

    m_entries.clear();
    m_indexById.clear();
}

QList<PluginDescriptor> PluginManager::descriptors() const
{
    QList<PluginDescriptor> result;
    result.reserve(static_cast<int>(m_entries.size()));
    for (const Entry& entry : m_entries) {
        result.append(entry.descriptor);
    }
    return result;
}

const PluginDescriptor* PluginManager::descriptor(const QString& id) const
{
    const auto it = m_indexById.constFind(id);
    if (it == m_indexById.constEnd()) {
        return nullptr;
    }
    return &m_entries.at(static_cast<std::size_t>(it.value())).descriptor;
}

QList<PluginLoadError> PluginManager::rejectedPlugins() const
{
    return m_errors;
}

void PluginManager::reject(const QString& filePath,
                           const QString& pluginId,
                           const QString& reason)
{
    PluginLoadError error;
    error.filePath = filePath;
    error.pluginId = pluginId;
    error.message = reason;
    m_errors.append(error);

    logWarn(kLogCategory,
            QStringLiteral("拒绝插件 %1：%2")
                .arg(QDir::toNativeSeparators(filePath), reason));

    emit pluginRejected(filePath, reason);
}

} // namespace litetools
