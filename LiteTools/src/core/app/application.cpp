#include "app/application.h"

#include "app/command_line.h"
#include "app/single_instance.h"
#include "config/settings_store.h"
#include "db/database.h"
#include "db/migrations.h"
#include "log/logger.h"
#include "paths/app_paths.h"
#include "plugin/plugin_manager.h"
#include "version.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QStyle>
#include <QStyleFactory>

namespace litetools {
namespace {

const QString kAppCategory = QStringLiteral("lt.app");
const QString kDbCategory = QStringLiteral("lt.db");
const QString kPluginCategory = QStringLiteral("lt.plugin.loader");

} // namespace

Application::Application(QApplication* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
{
}

Application::~Application()
{
    // 析构顺序即资源释放顺序：插件 -> 设置 -> 数据库 -> 单实例（释放锁/套接字） -> 日志
    if (m_plugins) {
        logInfo(kPluginCategory, QStringLiteral("卸载插件。"));
        m_plugins.reset();
    }
    m_settings.reset();
    if (m_database) {
        m_database->close();
        m_database.reset();
    }
    m_instance.reset();

    if (m_loggerInstalled) {
        logInfo(kAppCategory, QStringLiteral("LiteTools 退出"));
        flushLogger();
        shutdownLogger();
        m_loggerInstalled = false;
    }
}

Application::InitResult Application::initialize(QString* errorMessage)
{
    if (m_app == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("QApplication 尚未创建，无法初始化应用。");
        }
        return InitResult::Failed;
    }

    // ---------------------------------------------------------------- 元信息
    // QStandardPaths 的数据目录依赖这些字段，必须先设置
    QCoreApplication::setApplicationName(QStringLiteral("LiteTools"));
    QCoreApplication::setApplicationVersion(versionString());
    QCoreApplication::setOrganizationName(QStringLiteral("LiteTools"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("litetools.com"));
    QApplication::setApplicationDisplayName(QStringLiteral("LiteTools"));

    // 双端一致的样式基线（Windows 原生样式会吞掉大量 QSS 细节）
    if (QStyle* fusion = QStyleFactory::create(QStringLiteral("Fusion"))) {
        QApplication::setStyle(fusion);
    }

    // ---------------------------------------------------------------- 命令行
    auto options = std::make_unique<CommandLineOptions>();
    if (!parseCommandLine(options.get(), errorMessage)) {
        return InitResult::Failed;
    }
    m_options = std::move(options);

    // ---------------------------------------------------------------- 路径
    m_paths = std::make_unique<AppPaths>(
        AppPaths::resolve(m_options->portable, m_options->dataDir));
    if (!m_paths->ensureDirectories(errorMessage)) {
        return InitResult::Failed;
    }

    // ---------------------------------------------------------------- 日志
    QString loggingError;
    if (setUpLogging(&loggingError)) {
        m_loggerInstalled = true;
    } else {
        m_degraded = true;
        // 此时日志处理器还没装，qWarning 走 Qt 默认输出，能落到 stderr
        qWarning().noquote() << QStringLiteral("[LiteTools] 日志初始化失败：") << loggingError;
    }

    logInfo(kAppCategory, QStringLiteral("启动 LiteTools %1（Qt %2）")
                              .arg(versionString(), QString::fromLatin1(qVersion())));
    logInfo(kAppCategory, QStringLiteral("数据目录：%1")
                              .arg(QDir::toNativeSeparators(m_paths->dataDir())));
    logInfo(kAppCategory, QStringLiteral("日志目录：%1")
                              .arg(QDir::toNativeSeparators(m_paths->logDir())));

    if (m_paths->usedFallback()) {
        logWarn(kAppCategory,
                QStringLiteral("程序目录不可写，数据与日志已回退到用户目录；"
                               "如需就地保存，请把程序放到可写目录或使用 --data-dir。"));
    }

    QString modeDescription;
    if (m_paths->usedFallback()) {
        modeDescription = QStringLiteral("用户目录（程序目录不可写，已回退）");
    } else if (m_paths->isPortable()) {
        modeDescription = QStringLiteral("程序目录（便携）");
    } else {
        modeDescription = QStringLiteral("程序目录");
    }
    logInfo(kAppCategory, QStringLiteral("运行模式：%1").arg(modeDescription));

    // ---------------------------------------------------------------- 单实例
    m_instance = std::make_unique<SingleInstance>(
        m_paths->instanceLockPath(),
        SingleInstance::makeServerName(m_paths->dataDir()));

    QString instanceError;
    switch (m_instance->acquire(&instanceError)) {
    case SingleInstance::AcquireResult::Primary:
        connect(m_instance.get(), &SingleInstance::activationRequested,
                this, &Application::activationRequested);
        break;
    case SingleInstance::AcquireResult::Secondary:
        logInfo(kAppCategory, QStringLiteral("已有实例在运行，已请求其激活窗口。"));
        m_instance->notifyPrimary();
        return InitResult::AlreadyRunning;
    case SingleInstance::AcquireResult::Failed:
        if (errorMessage != nullptr) {
            *errorMessage = instanceError;
        }
        return InitResult::Failed;
    }

    // ---------------------------------------------------------------- 数据库
    m_database = std::make_unique<Database>();
    bool recreatedAfterCorruption = false;
    QString databaseError;

    if (!m_database->open(m_paths->databasePath(), &databaseError, &recreatedAfterCorruption)) {
        m_degraded = true;
        logError(kDbCategory, QStringLiteral("数据库不可用，配置将仅在内存中生效：%1")
                                  .arg(databaseError));
        m_database.reset();
    } else {
        if (recreatedAfterCorruption) {
            logWarn(kDbCategory, QStringLiteral("检测到损坏的数据库，已备份原文件并重建。"));
        }

        QString migrationError;
        if (!db::applyMigrations(*m_database, &migrationError)) {
            m_degraded = true;
            logError(kDbCategory, QStringLiteral("数据库迁移失败，配置将仅在内存中生效：%1")
                                      .arg(migrationError));
            m_database->close();
            m_database.reset();
        } else {
            logInfo(kDbCategory, QStringLiteral("数据库就绪：%1")
                                     .arg(QDir::toNativeSeparators(m_paths->databasePath())));
        }
    }

    // ---------------------------------------------------------------- 设置
    m_settings = std::make_unique<SettingsStore>(m_database.get());
    if (!m_settings->isPersistent()) {
        logWarn(kAppCategory, QStringLiteral("设置当前为内存模式，重启后修改会丢失。"));
    }

    if (m_options->resetConfig) {
        if (m_settings->resetAll()) {
            logInfo(kAppCategory, QStringLiteral("已按 --reset-config 清空本地设置。"));
        } else {
            logWarn(kAppCategory, QStringLiteral("清空本地设置失败。"));
        }
    }

    // ---------------------------------------------------------------- 插件
    // 步骤 5：只做发现、校验、实例化与注册；initialize/activate 在步骤 6 接入。
    m_plugins = std::make_unique<PluginManager>(m_paths->pluginsDir());
    const PluginManager::ScanSummary pluginSummary = m_plugins->scanAndLoad();

    logInfo(kPluginCategory,
            QStringLiteral("插件扫描完成：候选 %1，加载 %2，拒绝 %3")
                .arg(pluginSummary.candidates)
                .arg(pluginSummary.loaded)
                .arg(pluginSummary.rejected));

    const QList<PluginDescriptor> loadedPlugins = m_plugins->descriptors();
    for (const PluginDescriptor& descriptor : loadedPlugins) {
        logInfo(kPluginCategory,
                QStringLiteral("插件就绪：%1（%2）v%3，能力：%4")
                    .arg(descriptor.metadata.name,
                         descriptor.id,
                         descriptor.metadata.version,
                         descriptor.capabilities.isEmpty()
                             ? QStringLiteral("无")
                             : descriptor.capabilities.join(QStringLiteral(", "))));
    }

    logInfo(kAppCategory, QStringLiteral("初始化完成。"));
    // 启动完成即落盘，便于用户第一时间核对日志文件内容（平时靠 warn 级自动 flush）
    flushLogger();
    return InitResult::Ok;
}

int Application::exec()
{
    return (m_app != nullptr) ? m_app->exec() : 1;
}

bool Application::setUpLogging(QString* errorMessage)
{
    const LogLevel level = (m_options && m_options->verbose) ? LogLevel::Debug : LogLevel::Info;
    return installLogger(m_paths->logDir(), level, errorMessage);
}

} // namespace litetools
