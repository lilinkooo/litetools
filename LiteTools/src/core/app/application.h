#ifndef LITETOOLS_CORE_APPLICATION_H
#define LITETOOLS_CORE_APPLICATION_H

#include <QObject>
#include <QString>

#include <memory>

class QApplication;
class QWidget;

namespace litetools {

class AppPaths;
class Database;
class EventBus;
class PageRegistry;
class PluginManager;
class PluginStateStore;
class SettingsStore;
class SingleInstance;
class ThemeManager;
struct CommandLineOptions;

/*!
    \brief 宿主启动编排。

    初始化顺序（任何一步失败都要能说清楚原因，见 docs/adr/0003）：

        应用元信息 -> 命令行 -> 路径 -> 日志 -> 单实例 -> 数据库/迁移 -> 设置

    \note 本类不创建主窗口：窗口属于 src/ui，由 src/app 装配，
          core 对 ui 零依赖。
*/
class Application : public QObject
{
    Q_OBJECT

public:
    enum class InitResult {
        Ok,             //!< 正常启动
        OkExit,         //!< 初始化成功但无需进入事件循环（如 --list-plugins）
        AlreadyRunning, //!< 已有实例，已请求其激活窗口，本进程应直接退出
        Failed          //!< 初始化失败，errorMessage 说明原因
    };

    explicit Application(QApplication* app, QObject* parent = nullptr);
    ~Application() override;

    InitResult initialize(QString* errorMessage = nullptr);

    //! 进入事件循环，返回进程退出码
    int exec();

    /*!
        \brief 主窗口创建后调用：把宿主窗口交给插件，执行 initialize -> activate。

        放在窗口创建之后而不是 initialize() 里，是因为插件初始化通常需要
        `hostWindow()`（挂父窗口、接 UI 事件），而窗口属于 ui 层。
    */
    void startPlugins(QWidget* hostWindow);

    //! 设置存储（始终非空；数据库不可用时为仅内存模式）
    SettingsStore* settings() const { return m_settings.get(); }

    //! 路径集合（初始化成功后非空）
    const AppPaths* paths() const { return m_paths.get(); }

    //! 插件管理器（初始化成功后非空）
    PluginManager* plugins() const { return m_plugins.get(); }

    EventBus* events() const { return m_events.get(); }
    PageRegistry* pages() const { return m_pages.get(); }
    ThemeManager* theme() const { return m_theme.get(); }

    //! 是否处于降级模式（日志或数据库不可用）
    bool isDegraded() const { return m_degraded; }

signals:
    //! 第二次启动的实例请求激活窗口
    void activationRequested();

    //! 插件请求切换到某个页面（步骤 9 由导航栏处理）
    void navigationRequested(const QString& pageId);

    //! 插件请求显示提示（level: 0=Info 1=Success 2=Warning 3=Error）
    void notificationRequested(const QString& title, const QString& message, int level);

private:
    //! 安装日志；失败不致命，但要记录并降级
    bool setUpLogging(QString* errorMessage);

    //! 本进程作为"被外部快捷键启动"的主实例时，等插件就绪后再触发
    void triggerPendingShortcut();

    QApplication* m_app = nullptr;
    std::unique_ptr<CommandLineOptions> m_options;
    std::unique_ptr<AppPaths> m_paths;
    std::unique_ptr<Database> m_database;
    std::unique_ptr<SettingsStore> m_settings;
    std::unique_ptr<EventBus> m_events;
    std::unique_ptr<PageRegistry> m_pages;
    std::unique_ptr<ThemeManager> m_theme;
    std::unique_ptr<PluginStateStore> m_pluginStates;
    std::unique_ptr<PluginManager> m_plugins;
    std::unique_ptr<SingleInstance> m_instance;
    QWidget* m_hostWindow = nullptr;
    int m_pendingShortcutOwner = 0;
    bool m_loggerInstalled = false;
    bool m_degraded = false;
};

} // namespace litetools

#endif // LITETOOLS_CORE_APPLICATION_H
