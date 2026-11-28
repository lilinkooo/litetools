#include "filesearch_plugin.h"

#include "filesearch_panel.h"
#include "filesearch_page.h"
#include "filesearch_types.h"

#include "litetools/plugin/IHostContext.h"

#include <QCursor>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QWidget>

namespace {

const QString kPageId = QStringLiteral("filesearch.search");
const QString kDefaultHotkey = QStringLiteral("Ctrl+Alt+F");

litetools::plugin::PluginMetadata readMetadataFromResource()
{
    QFile file(QStringLiteral(":/filesearch/metadata.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return {};
    }
    return litetools::plugin::PluginMetadata::fromJson(document.object());
}

QStringList normalizedRoots(const QStringList& roots)
{
    QStringList result;
    for (const QString& path : roots) {
        const QString trimmed = path.trimmed();
        if (!trimmed.isEmpty() && !result.contains(trimmed)) {
            result.append(trimmed);
        }
    }
    return result;
}

QStringList normalizedList(const QStringList& items)
{
    QStringList result;
    for (const QString& item : items) {
        const QString trimmed = item.trimmed();
        if (!trimmed.isEmpty() && !result.contains(trimmed)) {
            result.append(trimmed);
        }
    }
    return result;
}

//! 把本次用到的目录并入最近历史：最近的在前，去重并裁剪长度
QStringList mergedRecent(QStringList recent, const QStringList& used)
{
    for (const QString& root : used) {
        recent.removeAll(root);
        recent.prepend(root);
    }

    while (recent.size() > FileSearchPreferences::kMaxRecentRoots) {
        recent.removeLast();
    }
    return recent;
}

} // namespace

FileSearchPlugin::FileSearchPlugin(QObject* parent)
    : QObject(parent)
{
}

litetools::plugin::PluginMetadata FileSearchPlugin::metadata() const
{
    static const litetools::plugin::PluginMetadata cached = readMetadataFromResource();
    return cached;
}

bool FileSearchPlugin::onInitialize(QString* errorMessage)
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("宿主上下文不可用。");
        }
        return false;
    }

    loadPreferences();

    const QString hotkeyText =
        host->storage()->value(QStringLiteral("hotkey/panel"), kDefaultHotkey).toString();
    m_panelHotkey = QKeySequence::fromString(hotkeyText, QKeySequence::PortableText);

    host->logger()->info(
        QStringLiteral("初始化完成：无索引直接检索；范围 %1 个，排除 %2 条，快捷键 %3。")
            .arg(m_prefs.roots.size())
            .arg(m_prefs.excludes.size())
            .arg(m_panelHotkey.isEmpty()
                     ? QStringLiteral("（未设置）")
                     : m_panelHotkey.toString(QKeySequence::NativeText)));
    return true;
}

void FileSearchPlugin::onActivate()
{
    applyHotkey(nullptr);
}

void FileSearchPlugin::onDeactivate()
{
    unregisterHotkey();
    hidePanel();
}

void FileSearchPlugin::onShutdown()
{
    unregisterHotkey();
    destroyPanel();

    if (!m_page.isNull()) {
        m_page->detachHost();
    }
    m_page = nullptr;
}

QList<litetools::plugin::PageDescriptor> FileSearchPlugin::pages() const
{
    litetools::plugin::PageDescriptor page;
    page.id = kPageId;
    page.title = QStringLiteral("文件搜索");
    page.iconName = QStringLiteral("filesearch");
    page.order = 30;
    return { page };
}

QWidget* FileSearchPlugin::createPage(const QString& pageId, QWidget* parent)
{
    if (pageId != kPageId) {
        return nullptr;
    }
    if (!m_page.isNull()) {
        return m_page.data();
    }

    auto* page = new FileSearchPage(this, parent);
    m_page = page;
    return page;
}

// ---------------------------------------------------------------------------
// 设置读写
// ---------------------------------------------------------------------------

void FileSearchPlugin::loadPreferences()
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr || host->storage() == nullptr) {
        m_prefs.roots = QStringList{ QDir::homePath() };
        return;
    }

    litetools::plugin::IStorage* storage = host->storage();

    m_prefs.roots = storage->value(QStringLiteral("prefs/roots")).toStringList();
    if (m_prefs.roots.isEmpty()) {
        m_prefs.roots = QStringList{ QDir::homePath() };
    }

    m_prefs.recentRoots = storage->value(QStringLiteral("prefs/recentRoots")).toStringList();
    m_prefs.excludes = storage->value(QStringLiteral("prefs/excludes")).toStringList();
    m_prefs.includeHidden =
        storage->value(QStringLiteral("prefs/includeHidden"), false).toBool();
    m_prefs.matchCase = storage->value(QStringLiteral("prefs/matchCase"), false).toBool();
    m_prefs.typeFilter = storage->value(QStringLiteral("prefs/typeFilter"), 0).toInt();
    m_prefs.extensions = storage->value(QStringLiteral("prefs/extensions")).toString();
    m_prefs.maxResults =
        storage->value(QStringLiteral("prefs/maxResults"), 2000).toInt();
}

void FileSearchPlugin::persistPreferences()
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr || host->storage() == nullptr) {
        return;
    }

    litetools::plugin::IStorage* storage = host->storage();
    storage->setValue(QStringLiteral("prefs/roots"), m_prefs.roots);
    storage->setValue(QStringLiteral("prefs/recentRoots"), m_prefs.recentRoots);
    storage->setValue(QStringLiteral("prefs/excludes"), m_prefs.excludes);
    storage->setValue(QStringLiteral("prefs/includeHidden"), m_prefs.includeHidden);
    storage->setValue(QStringLiteral("prefs/matchCase"), m_prefs.matchCase);
    storage->setValue(QStringLiteral("prefs/typeFilter"), m_prefs.typeFilter);
    storage->setValue(QStringLiteral("prefs/extensions"), m_prefs.extensions);
    storage->setValue(QStringLiteral("prefs/maxResults"), m_prefs.maxResults);
}

FileSearchPreferences FileSearchPlugin::preferences() const
{
    return m_prefs;
}

void FileSearchPlugin::setPreferences(const FileSearchPreferences& prefs)
{
    FileSearchPreferences sanitized = prefs;
    sanitized.roots = normalizedRoots(prefs.roots);
    sanitized.excludes = normalizedList(prefs.excludes);
    sanitized.typeFilter = qBound(0, prefs.typeFilter, 2);
    sanitized.maxResults = qBound(FileSearchPreferences::kMinResults,
                                  prefs.maxResults,
                                  FileSearchPreferences::kMaxResults);

    // 只有真实存在的目录才进历史，避免历史里堆满打错的路径
    sanitized.recentRoots =
        mergedRecent(m_prefs.recentRoots, filesearch::existingDirectories(sanitized.roots));

    m_prefs = sanitized;
    persistPreferences();
}

void FileSearchPlugin::clearRecentRoots()
{
    m_prefs.recentRoots.clear();
    persistPreferences();
}

void FileSearchPlugin::logSearchSummary(int scanned, int matched, qint64 elapsedMs)
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr || host->logger() == nullptr) {
        return;
    }

    const double seconds = static_cast<double>(elapsedMs) / 1000.0;
    const double perSecond =
        (elapsedMs > 0) ? (static_cast<double>(scanned) * 1000.0 / static_cast<double>(elapsedMs))
                        : 0.0;

    host->logger()->info(
        QStringLiteral("搜索汇总：范围 %1 个，扫描 %2 项，命中 %3 项，用时 %4 秒，平均 %5 项/秒。")
            .arg(m_prefs.roots.size())
            .arg(scanned)
            .arg(matched)
            .arg(seconds, 0, 'f', 2)
            .arg(perSecond, 0, 'f', 0));
}

// ---------------------------------------------------------------------------
// 全局快捷键与面板
// ---------------------------------------------------------------------------

bool FileSearchPlugin::applyHotkey(QString* errorMessage)
{
    unregisterHotkey();
    m_hotkeyStatus.clear();

    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr || host->globalShortcut() == nullptr) {
        m_hotkeyStatus = QStringLiteral("宿主未提供全局快捷键服务");
        if (errorMessage != nullptr) {
            *errorMessage = m_hotkeyStatus;
        }
        return false;
    }

    if (m_hotkeySuspended) {
        m_hotkeyStatus = QStringLiteral("编辑中：快捷键已暂停");
        return true;
    }

    if (m_panelHotkey.isEmpty()) {
        m_hotkeyStatus = QStringLiteral("未设置（已禁用）");
        host->logger()->info(QStringLiteral("唤出快捷键为空，跳过全局快捷键注册。"));
        return true;
    }

    if (!host->globalShortcut()->isSupported()) {
        m_hotkeyStatus = QStringLiteral("当前会话不支持全局快捷键");
        if (errorMessage != nullptr) {
            *errorMessage = m_hotkeyStatus;
        }
        host->logger()->info(QStringLiteral("当前平台不支持全局快捷键，%1 未注册。")
                                 .arg(m_panelHotkey.toString(QKeySequence::NativeText)));
        return false;
    }

    QString error;
    if (!host->globalShortcut()->registerShortcut(
            m_panelHotkey, [this]() { onHotkeyTriggered(); }, &error)) {
        m_hotkeyStatus = QStringLiteral("注册失败：%1").arg(error);
        if (errorMessage != nullptr) {
            *errorMessage = error;
        }
        host->logger()->warn(QStringLiteral("全局快捷键 %1 注册失败：%2")
                                 .arg(m_panelHotkey.toString(QKeySequence::NativeText), error));
        return false;
    }

    m_hotkeyRegistered = true;
    m_hotkeyStatus = QStringLiteral("已注册：%1（%2）")
                         .arg(m_panelHotkey.toString(QKeySequence::NativeText),
                              host->globalShortcut()->backendName());
    host->logger()->info(QStringLiteral("已注册全局快捷键 %1（后端 %2）。")
                             .arg(m_panelHotkey.toString(QKeySequence::NativeText),
                                  host->globalShortcut()->backendName()));
    return true;
}

void FileSearchPlugin::unregisterHotkey()
{
    if (!m_hotkeyRegistered) {
        return;
    }
    m_hotkeyRegistered = false;

    litetools::plugin::IHostContext* host = hostContext();
    if (host != nullptr && host->globalShortcut() != nullptr) {
        host->globalShortcut()->unregisterShortcut();
        host->logger()->info(QStringLiteral("已注销全局快捷键。"));
    }
}

bool FileSearchPlugin::setPanelHotkey(const QKeySequence& sequence)
{
    if (sequence == m_panelHotkey && m_hotkeyRegistered) {
        return true;
    }

    const QKeySequence previous = m_panelHotkey;
    m_panelHotkey = sequence;

    QString failure;
    if (applyHotkey(&failure)) {
        litetools::plugin::IHostContext* host = hostContext();
        if (host != nullptr && host->storage() != nullptr) {
            host->storage()->setValue(QStringLiteral("hotkey/panel"),
                                      sequence.toString(QKeySequence::PortableText));
        }
        return true;
    }

    // 新组合不可用：回滚，避免用户"改一次就彻底没了"
    m_panelHotkey = previous;
    applyHotkey(nullptr);
    m_hotkeyStatus = QStringLiteral("修改失败（已恢复原快捷键）：%1").arg(failure);

    litetools::plugin::IHostContext* host = hostContext();
    if (host != nullptr && host->notifier() != nullptr) {
        host->notifier()->notify(QStringLiteral("文件搜索"),
                                 QStringLiteral("快捷键修改失败：%1").arg(failure),
                                 litetools::plugin::NotificationLevel::Warning);
    }
    return false;
}

void FileSearchPlugin::setHotkeySuspended(bool suspended)
{
    if (m_hotkeySuspended == suspended) {
        return;
    }

    m_hotkeySuspended = suspended;
    applyHotkey(nullptr);
}

QKeySequence FileSearchPlugin::panelHotkey() const
{
    return m_panelHotkey;
}

bool FileSearchPlugin::hotkeySupported() const
{
    litetools::plugin::IHostContext* host = hostContext();
    return (host != nullptr) && (host->globalShortcut() != nullptr)
           && host->globalShortcut()->isSupported();
}

QString FileSearchPlugin::hotkeyStatus() const
{
    return m_hotkeyStatus;
}

void FileSearchPlugin::onHotkeyTriggered()
{
    if (hostContext() == nullptr) {
        return;
    }

    // 与剪贴板面板一致的开关行为：面板已打开时再按一次收起
    if (m_panel != nullptr && m_panel->isVisible()) {
        m_panel->hide();
        return;
    }

    showPanel();
}

void FileSearchPlugin::showQuickPanel()
{
    showPanel();
}

void FileSearchPlugin::showPanel()
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr) {
        return;
    }

    if (m_panel == nullptr) {
        m_panel = new FileSearchPanel(this);
    }

    m_panel->popupAt(QCursor::pos());
    host->logger()->info(
        QStringLiteral("文件搜索面板已唤起（范围 %1 个）。").arg(m_prefs.roots.size()));
}

void FileSearchPlugin::hidePanel()
{
    if (m_panel != nullptr) {
        m_panel->hide();
    }
}

void FileSearchPlugin::destroyPanel()
{
    if (m_panel == nullptr) {
        return;
    }

    m_panel->shutdown();
    delete m_panel;
    m_panel = nullptr;
}
