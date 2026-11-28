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
      · notifier —— 暂以日志代替（Toast 在步骤 9 落地）；
      · theme    —— 暂为占位实现（令牌体系在步骤 8 落地）。

    后两者会在对应步骤替换为真实实现，接口不变，插件无需改动。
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
};

} // namespace litetools

#endif // LITETOOLS_CORE_PLUGIN_HOST_CONTEXT_H
