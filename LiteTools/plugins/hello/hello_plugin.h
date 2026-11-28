#ifndef LITETOOLS_HELLO_PLUGIN_H
#define LITETOOLS_HELLO_PLUGIN_H

#include <QObject>

#include "litetools/plugin/IPageProvider.h"
#include "litetools/plugin/ISettingsPageProvider.h"
#include "litetools/plugin/PluginBase.h"

/*!
    \brief 插件契约的最小示例，同时作为第三方插件的参照。

    演示四件事：

      1. 类同时继承 QObject（给 moc 用）与 PluginBase（生命周期骨架）；
      2. 用 Q_PLUGIN_METADATA 声明 IID 与 metadata.json；
      3. 通过可选能力 IPageProvider 贡献一个页面；
      4. 通过可选能力 ISettingsPageProvider 在宿主「设置」页里贡献一个分区。

    \note 设置分区的控件由宿主创建与销毁；插件只填内容。
*/
class HelloPlugin : public QObject,
                    public litetools::plugin::PluginBase,
                    public litetools::plugin::IPageProvider,
                    public litetools::plugin::ISettingsPageProvider
{
    Q_OBJECT
    // IID 必须手写字面量：moc 不展开宏（见 plugin_version.h）
    Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/2.0" FILE "metadata.json")
    Q_INTERFACES(litetools::plugin::IPlugin
                 litetools::plugin::IPageProvider
                 litetools::plugin::ISettingsPageProvider)

public:
    explicit HelloPlugin(QObject* parent = nullptr);

    litetools::plugin::PluginMetadata metadata() const override;

    // ---- IPageProvider
    QList<litetools::plugin::PageDescriptor> pages() const override;
    QWidget* createPage(const QString& pageId, QWidget* parent) override;

    // ---- ISettingsPageProvider
    QString title() const override;
    QString iconName() const override;
    QWidget* createSettingsPage(QWidget* parent) override;

protected:
    bool onInitialize(QString* errorMessage) override;
};

#endif // LITETOOLS_HELLO_PLUGIN_H
