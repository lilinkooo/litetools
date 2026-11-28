#ifndef LITETOOLS_HELLO_PLUGIN_H
#define LITETOOLS_HELLO_PLUGIN_H

#include <QObject>

#include "litetools/plugin/IPageProvider.h"
#include "litetools/plugin/PluginBase.h"

/*!
    \brief 插件契约的最小示例（步骤 4：只保证能编译出插件二进制）。

    它同时演示了三件事，后续 hello 就不再改动，作为第三方插件的参照：

      1. 类同时继承 QObject（给 moc 用）与 PluginBase（生命周期骨架）；
      2. 用 Q_PLUGIN_METADATA 声明 IID 与 metadata.json；
      3. 通过可选能力接口 IPageProvider 贡献一个页面。

    \note 步骤 5 才会接入加载器；当前这个插件编译出来但不会被宿主加载。
*/
class HelloPlugin : public QObject,
                    public litetools::plugin::PluginBase,
                    public litetools::plugin::IPageProvider
{
    Q_OBJECT
    // IID 必须手写字面量：moc 不展开宏（见 plugin_version.h）
    Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/2.0" FILE "metadata.json")
    Q_INTERFACES(litetools::plugin::IPlugin litetools::plugin::IPageProvider)

public:
    explicit HelloPlugin(QObject* parent = nullptr);

    litetools::plugin::PluginMetadata metadata() const override;

    QList<litetools::plugin::PageDescriptor> pages() const override;
    QWidget* createPage(const QString& pageId, QWidget* parent) override;

protected:
    bool onInitialize(QString* errorMessage) override;
};

#endif // LITETOOLS_HELLO_PLUGIN_H
