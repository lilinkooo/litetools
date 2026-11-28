#ifndef LITETOOLS_CORE_PLUGIN_HOST_CONTEXT_H
#define LITETOOLS_CORE_PLUGIN_HOST_CONTEXT_H

#include <QString>

#include <functional>
#include <memory>

#include "litetools/plugin/IHostContext.h"

class QWidget;

namespace litetools {

class Database;
class EventBus;
class ThemeManager;

/*!
    \brief IHostContext 的实现：插件访问宿主能力的唯一通道（每个插件一个实例）。

    生命周期与插件一致：`PluginManager::initializeAndActivate()` 创建，
    `shutdownAll()` 在插件 `shutdown()` 返回后销毁。

    服务实现现状：

      · logger   —— 真实实现，写宿主日志（分类 `lt.plugin.<id>`）；
      · events   —— 宿主 EventBus；
      · storage  —— 真实实现（plugin_kv + 带前缀的表名 + SQL 直通）；
      · notifier —— 转成宿主 notificationRequested，由 UI 层决定呈现方式；
      · theme    —— 转发 ThemeManager 的令牌与主题变更；
      · globalShortcut / inputInjector —— 平台实现（API 2 新增）。

    \note 平台相关实现放在 src/core/platform，插件只看到 SDK 接口。
*/
class HostContext final : public plugin::IHostContext
{
public:
    HostContext(QString pluginId,
                Database* database,
                EventBus* eventBus,
                ThemeManager* themeManager,
                const QString& dataRoot,
                QWidget* hostWindow,
                std::function<void(const QString&)> navigationHandler,
                std::function<void(const QString&, const QString&, plugin::NotificationLevel)>
                    notificationHandler);
    ~HostContext() override;

    int hostApiVersion() const override;

    plugin::ILogger* logger() override;
    plugin::IEventBus* events() override;
    plugin::IStorage* storage() override;
    plugin::IThemeAccess* theme() override;
    plugin::INotifier* notifier() override;
    plugin::IGlobalShortcut* globalShortcut() override;
    plugin::IInputInjector* inputInjector() override;

    QString pluginDataDir() const override;
    QWidget* hostWindow() override;
    void requestNavigation(const QString& pageId) override;

private:
    QString m_pluginId;
    QString m_pluginDataDir;
    QWidget* m_hostWindow = nullptr;
    std::function<void(const QString&)> m_navigationHandler;
    plugin::IEventBus* m_eventBus = nullptr;

    std::unique_ptr<plugin::ILogger> m_logger;
    std::unique_ptr<plugin::IStorage> m_storage;
    std::unique_ptr<plugin::IThemeAccess> m_theme;
    std::unique_ptr<plugin::INotifier> m_notifier;
    std::unique_ptr<plugin::IGlobalShortcut> m_globalShortcut;
    std::unique_ptr<plugin::IInputInjector> m_inputInjector;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PLUGIN_HOST_CONTEXT_H
