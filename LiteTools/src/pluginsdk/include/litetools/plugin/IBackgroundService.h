#ifndef LITETOOLS_PLUGIN_IBACKGROUND_SERVICE_H
#define LITETOOLS_PLUGIN_IBACKGROUND_SERVICE_H

#include <QString>
#include <QtPlugin>

namespace litetools {
namespace plugin {

/*!
    \brief 可选能力：需要随插件启停的后台工作。

    典型场景：剪贴板监听、目录监视、定时任务。

    约定：

      · `start()` / `stop()` 由插件在 `activate()` / `deactivate()` 中调用（宿主不直接调用，
        以免与插件内部状态机冲突），宿主只在 `shutdown()` 时兜底要求已停止；
      · `start()` 失败要写回原因，并保证没有残留线程/定时器；
      · 后台线程不得直接操作 QWidget、QClipboard 或事件总线的 UI 回调。
*/
class IBackgroundService
{
public:
    virtual ~IBackgroundService() = default;

    virtual bool start(QString* errorMessage) = 0;
    virtual void stop() = 0;
};

} // namespace plugin
} // namespace litetools

Q_DECLARE_INTERFACE(litetools::plugin::IBackgroundService,
                    "com.litetools.plugin.IBackgroundService/1.0")

#endif // LITETOOLS_PLUGIN_IBACKGROUND_SERVICE_H
