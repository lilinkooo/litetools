#ifndef LITETOOLS_PLUGIN_IHOST_CONTEXT_H
#define LITETOOLS_PLUGIN_IHOST_CONTEXT_H

#include <QString>

#include "ISystemIntegration.h"
#include "plugin_services.h"

class QWidget;

namespace litetools {
namespace plugin {

/*!
    \brief 宿主提供给插件的全部能力入口。

    生命周期：从 `IPlugin::initialize()` 传入，到 `IPlugin::shutdown()` 返回为止。
    插件不得长期缓存它到别的线程，也不得在 shutdown 之后再回调。

    \note 这是插件与宿主的**唯一**耦合点：插件不 include 宿主实现头文件，
          也不链接宿主库，因此宿主内部重构不会破坏已编译插件。
*/
class IHostContext
{
public:
    virtual ~IHostContext() = default;

    //! 宿主插件 API 版本（与 LT_PLUGIN_API_VERSION 比较）
    virtual int hostApiVersion() const = 0;

    virtual ILogger* logger() = 0;
    virtual IEventBus* events() = 0;
    virtual IStorage* storage() = 0;
    virtual IThemeAccess* theme() = 0;
    virtual INotifier* notifier() = 0;

    //! 全局快捷键（API 2 新增）；平台不支持时 isSupported() 为 false
    virtual IGlobalShortcut* globalShortcut() = 0;

    //! 输入注入：把内容"粘贴"到唤起面板之前的前台窗口（API 2 新增）
    virtual IInputInjector* inputInjector() = 0;

    //! 插件私有数据目录（已创建，随插件 id 隔离）
    virtual QString pluginDataDir() const = 0;

    //! 宿主主窗口；插件只能把它当作父窗口，不得 reparent 或接管其生命周期
    virtual QWidget* hostWindow() = 0;

    //! 请求宿主切换到某个已注册页面（用于"从通知跳到对应页面"这类交互）
    virtual void requestNavigation(const QString& pageId) = 0;
};

} // namespace plugin
} // namespace litetools

#endif // LITETOOLS_PLUGIN_IHOST_CONTEXT_H
