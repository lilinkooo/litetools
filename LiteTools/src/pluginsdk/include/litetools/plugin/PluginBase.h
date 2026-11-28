#ifndef LITETOOLS_PLUGIN_PLUGIN_BASE_H
#define LITETOOLS_PLUGIN_PLUGIN_BASE_H

#include <QtGlobal>

#include "IPlugin.h"

namespace litetools {
namespace plugin {

/*!
    \brief IPlugin 的便捷基类。

    把"保存宿主上下文"和生命周期转发做掉，插件只需实现感兴趣的钩子：

        class MyPlugin : public QObject,
                         public litetools::plugin::PluginBase,
                         public litetools::plugin::IPageProvider
        {
            Q_OBJECT
            Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/2.0" FILE "metadata.json")
            Q_INTERFACES(litetools::plugin::IPlugin litetools::plugin::IPageProvider)
        protected:
            bool onInitialize(QString* errorMessage) override;
        };

    这样写的两个理由：

      · 插件的 `activate/deactivate/shutdown` 顺序由基类保证，第三方不容易写漏；
      · 基类不是 QObject（避免与插件的 QObject 基类冲突），也不含 Q_OBJECT，
        不会产生 moc 重复定义。

    \note `onInitialize` 失败时宿主会紧接着调用 `shutdown()`，因此其中申请的
          资源在失败分支里也应可被 `onShutdown()` 安全释放。
*/
class PluginBase : public IPlugin
{
public:
    ~PluginBase() override = default;

    bool initialize(IHostContext* host, QString* errorMessage) final
    {
        m_host = host;
        return onInitialize(errorMessage);
    }

    void activate() final
    {
        onActivate();
    }

    void deactivate() final
    {
        onDeactivate();
    }

    void shutdown() final
    {
        onShutdown();
        m_host = nullptr;
    }

protected:
    //! 宿主上下文；仅在 initialize() 成功后到 shutdown() 之前有效
    IHostContext* hostContext() const
    {
        return m_host;
    }

    virtual bool onInitialize(QString* errorMessage)
    {
        Q_UNUSED(errorMessage)
        return true;
    }

    virtual void onActivate() {}
    virtual void onDeactivate() {}
    virtual void onShutdown() {}

private:
    IHostContext* m_host = nullptr;
};

} // namespace plugin
} // namespace litetools

#endif // LITETOOLS_PLUGIN_PLUGIN_BASE_H
