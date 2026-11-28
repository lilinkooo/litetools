#ifndef LITETOOLS_PLUGIN_IPLUGIN_H
#define LITETOOLS_PLUGIN_IPLUGIN_H

#include <QString>
#include <QtPlugin>

#include "plugin_metadata.h"

namespace litetools {
namespace plugin {

class IHostContext;

/*!
    \brief 所有插件必须实现的唯一接口。

    生命周期（宿主按序调用，全部在 GUI 线程）：

        initialize() -> [activate() -> deactivate()]* -> shutdown()

    约定：

      · `initialize()` 只在加载后调用一次；返回 false 时宿主立即 `shutdown()` 并丢弃该插件；
      · `activate()` / `deactivate()` 可成对出现多次，其中不得创建无法重复创建的资源；
      · `shutdown()` 之后不得再回调宿主，宿主随后才断开 IHostContext；
      · 任何方法都不得抛出异常，也不得调用 qFatal/abort。

    插件类还需要：

        Q_OBJECT
        Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/1.0" FILE "metadata.json")
        Q_INTERFACES(litetools::plugin::IPlugin ...)

    \note IID 必须手写字面量，moc 不会展开宏（见 plugin_version.h 的说明）。
*/
class IPlugin
{
public:
    virtual ~IPlugin() = default;

    //! 运行期元数据；必须与 metadata.json 一致
    virtual PluginMetadata metadata() const = 0;

    //! 注入宿主能力；失败时写回原因并返回 false
    virtual bool initialize(IHostContext* host, QString* errorMessage) = 0;

    //! 进入"可用"状态（导航出现、后台服务启动）
    virtual void activate() = 0;

    //! 停用（隐藏页面、停止后台工作），之后可以再次 activate()
    virtual void deactivate() = 0;

    //! 不可逆收尾：停线程、断信号、释放资源
    virtual void shutdown() = 0;
};

} // namespace plugin
} // namespace litetools

Q_DECLARE_INTERFACE(litetools::plugin::IPlugin, "com.litetools.plugin.IPlugin/1.0")

#endif // LITETOOLS_PLUGIN_IPLUGIN_H
