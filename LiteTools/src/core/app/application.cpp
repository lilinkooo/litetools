#include "app/application.h"

#include "app/command_line.h"
#include "app/single_instance.h"
#include "config/settings_store.h"
#include "db/database.h"
#include "db/migrations.h"
#include "event/event_bus.h"
#include "log/logger.h"
#include "paths/app_paths.h"
#include "plugin/host_context.h"
#include "plugin/page_registry.h"
#include "plugin/plugin_manager.h"
#include "plugin/plugin_state_store.h"
#include "platform/global_shortcut.h"
#include "theme/theme_manager.h"
#include "version.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QStyle>
#include <QStyleFactory>
#include <QTextStream>
#include <QTimer>

#include <cstdio>

namespace litetools {
namespace {

const QString kAppCategory = QStringLiteral("lt.app");
const QString kDbCategory = QStringLiteral("lt.db");
const QString kPluginCategory = QStringLiteral("lt.plugin.loader");
const QString kUiCategory = QStringLiteral("lt.ui");

//! 给 `--list-plugins` 用的状态文本
QString pluginStateText(PluginState state)
{
    switch (state) {
    case PluginState::Discovered:  return QStringLiteral("已发现");
    case PluginState::Loaded:      return QStringLiteral("已加载");
    case PluginState::Initialized: return QStringLiteral("已初始化");
    case PluginState::Active:      return QStringLiteral("运行中");
    case PluginState::Deactivated: return QStringLiteral("已停用");
    case PluginState::Disabled:    return QStringLiteral("已禁用");
    case PluginState::Failed:      return QStringLiteral("失败");
    }
    return QStringLiteral("未知");
}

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
        connect(m_instance.get(), &SingleInstance::shortcutRequested,
                this, [](int ownerId) {
                    if (!GlobalShortcutService::triggerShortcut(ownerId)) {
                        logWarn(kAppCategory,
                                QStringLiteral("外部快捷键请求未能触发（owner=%1）。")
                                    .arg(ownerId));
                    }
                });
        if (m_options->invokeShortcutOwner > 0) {
            // 没有已运行实例时，外部快捷键会把程序本身拉起来：
            // 先记下请求，等 startPlugins() 完成注册后再触发。
            m_pendingShortcutOwner = m_options->invokeShortcutOwner;
            logInfo(kAppCategory,
                    QStringLiteral("本次启动由外部快捷键触发，将在插件就绪后执行"
                                   "（owner=%1）。")
                        .arg(m_pendingShortcutOwner));
        }
        break;
    case SingleInstance::AcquireResult::Secondary: {
        const bool shortcutRequest = (m_options->invokeShortcutOwner > 0);
        const QString command =
            shortcutRequest
                ? SingleInstance::makeShortcutCommand(m_options->invokeShortcutOwner)
                : QStringLiteral("ACTIVATE");
        const bool notified = m_instance->notifyPrimary(command);
        if (shortcutRequest) {
            logInfo(kAppCategory,
                    QStringLiteral("已有实例在运行，已转交外部快捷键请求"
                                   "（owner=%1，%2）。")
                        .arg(m_options->invokeShortcutOwner)
                        .arg(notified ? QStringLiteral("已送达")
                                      : QStringLiteral("未送达")));
        } else {
            logInfo(kAppCategory,
                    QStringLiteral("已有实例在运行，已请求其激活窗口（%1）。")
                        .arg(notified ? QStringLiteral("已送达") : QStringLiteral("未送达")));
        }
        if (!notified) {
            logWarn(kAppCategory,
                    QStringLiteral("无法通过单实例通道通知已运行实例。"));
        }
        return InitResult::AlreadyRunning;
    }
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

    // ---------------------------------------------------------------- 主题
    // 必须早于窗口创建：全局 QSS 与 QPalette 要在控件构造前就位
    m_theme = std::make_unique<ThemeManager>(m_settings.get(), this);

    bool themeApplied = false;
    if (!m_options->theme.isEmpty()) {
        ThemeMode requested = ThemeMode::System;
        if (ThemeManager::parseMode(m_options->theme, &requested)) {
            // 命令行设置同样持久化：没有设置界面时，这是配置默认主题的入口
            m_theme->setMode(requested, true);
            themeApplied = true;
        } else {
            logWarn(kAppCategory,
                    QStringLiteral("无法识别的 --theme 值：%1（应为 light/dark/system），已忽略。")
                        .arg(m_options->theme));
        }
    }
    if (!themeApplied) {
        m_theme->applyInitialTheme();
    }

    // ---------------------------------------------------------------- 事件与页面
    // 事件总线与页面登记表必须先于插件管理器存在：HostContext 会引用它们
    m_events = std::make_unique<EventBus>(this);
    m_pages = std::make_unique<PageRegistry>(this);

    // ---------------------------------------------------------------- 插件状态
    m_pluginStates = std::make_unique<PluginStateStore>(m_database.get());

    // 命令行带来的启停请求先落库，再统一扫描，避免"先加载再禁用"
    for (const QString& pluginId : m_options->disablePlugins) {
        m_pluginStates->setEnabled(pluginId, false);
        logInfo(kPluginCategory, QStringLiteral("命令行禁用插件：%1").arg(pluginId));
    }
    for (const QString& pluginId : m_options->enablePlugins) {
        m_pluginStates->setEnabled(pluginId, true);
        logInfo(kPluginCategory, QStringLiteral("命令行启用插件：%1").arg(pluginId));
    }

    // ---------------------------------------------------------------- 插件
    // 步骤 6：扫描/加载仍在这里；initialize/activate 推迟到 startPlugins()
    //（那时主窗口已创建，插件才能拿到 hostWindow）。
    m_plugins = std::make_unique<PluginManager>(m_paths->pluginsDir());
    m_plugins->setPageRegistry(m_pages.get());
    m_plugins->setStateStore(m_pluginStates.get());
    m_plugins->setAllowUnloadOnLinux(
        m_settings->value(QStringLiteral("plugins/allowUnloadOnLinux"), false).toBool());
    m_plugins->setHostContextFactory([this](const QString& pluginId) {
        return std::make_unique<HostContext>(
            pluginId,
            m_database.get(),
            m_events.get(),
            m_theme.get(),
            m_paths->dataDir(),
            m_hostWindow,
            [this](const QString& pageId) { emit navigationRequested(pageId); },
            [this](const QString& title, const QString& message,
                   plugin::NotificationLevel level) {
                emit notificationRequested(title, message, static_cast<int>(level));
            });
    });

    const PluginManager::ScanSummary pluginSummary = m_plugins->scanAndLoad();

    logInfo(kPluginCategory,
            QStringLiteral("插件扫描完成：候选 %1，加载 %2，禁用 %3，拒绝 %4")
                .arg(pluginSummary.candidates)
                .arg(pluginSummary.loaded)
                .arg(pluginSummary.disabled)
                .arg(pluginSummary.rejected));

    const QList<PluginDescriptor> loadedPlugins = m_plugins->descriptors();
    for (const PluginDescriptor& descriptor : loadedPlugins) {
        logInfo(kPluginCategory,
                QStringLiteral("插件就绪：%1（%2）v%3，状态：%4，能力：%5")
                    .arg(descriptor.metadata.name,
                         descriptor.id,
                         descriptor.metadata.version,
                         pluginStateText(descriptor.state),
                         descriptor.capabilities.isEmpty()
                             ? QStringLiteral("无")
                             : descriptor.capabilities.join(QStringLiteral(", "))));
    }

    // --list-plugins：列出状态后直接退出，便于无 UI 环境下验证启停逻辑
    if (m_options->listPlugins) {
        QTextStream out(stdout);
        out << QStringLiteral("LiteTools %1 插件列表：%2\n")
                   .arg(versionString(), QDir::toNativeSeparators(m_paths->pluginsDir()));
        if (loadedPlugins.isEmpty()) {
            out << QStringLiteral("  （无）\n");
        }
        for (const PluginDescriptor& descriptor : loadedPlugins) {
            out << QStringLiteral("  %1\t%2\tv%3\t%4\n")
                       .arg(descriptor.id,
                            descriptor.metadata.name,
                            descriptor.metadata.version,
                            pluginStateText(descriptor.state));
        }
        out.flush();
        return InitResult::OkExit;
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

void Application::startPlugins(QWidget* hostWindow)
{
    m_hostWindow = hostWindow;

    if (!m_plugins) {
        return;
    }

    const PluginManager::ActivationSummary summary = m_plugins->initializeAndActivate();

    logInfo(kPluginCategory,
            QStringLiteral("插件初始化完成：成功 %1，失败 %2，注册页面 %3")
                .arg(summary.initialized)
                .arg(summary.failed)
                .arg(summary.pages));

    // 由外部快捷键拉起程序时，快捷键回调要等插件注册完成后才能执行；
    // 再延后到事件循环启动之后，避免主窗口的 show() 抢走面板的焦点。
    if (m_pendingShortcutOwner > 0) {
        QTimer::singleShot(0, this, [this]() { triggerPendingShortcut(); });
    }

    if (m_pages == nullptr) {
        return;
    }

    const QList<PageRegistry::Page> pages = m_pages->pages();
    for (const PageRegistry::Page& page : pages) {
        logInfo(kUiCategory,
                QStringLiteral("页面已注册：%1（%2，插件 %3）")
                    .arg(page.descriptor.title, page.descriptor.id, page.pluginId));
    }
}

void Application::triggerPendingShortcut()
{
    if (m_pendingShortcutOwner <= 0) {
        return;
    }

    const int ownerId = m_pendingShortcutOwner;
    m_pendingShortcutOwner = 0;

    if (!GlobalShortcutService::triggerShortcut(ownerId)) {
        logWarn(kAppCategory,
                QStringLiteral("外部快捷键启动请求没有可执行的回调（owner=%1）；"
                               "对应插件可能未启用或注册失败。")
                    .arg(ownerId));
    }
}

bool Application::setUpLogging(QString* errorMessage)
{
    const LogLevel level = (m_options && m_options->verbose) ? LogLevel::Debug : LogLevel::Info;
    return installLogger(m_paths->logDir(), level, errorMessage);
}

} // namespace litetools
