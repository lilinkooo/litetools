#ifndef LITETOOLS_PLUGIN_ISETTINGS_PAGE_PROVIDER_H
#define LITETOOLS_PLUGIN_ISETTINGS_PAGE_PROVIDER_H

#include <QString>
#include <QtPlugin>

class QWidget;

namespace litetools {
namespace plugin {

/*!
    \brief 可选能力：向"设置"贡献一个分页。

    每个插件最多一个设置页（更复杂的层级由插件页内自行组织），这样可以保证
    设置窗口的目录结构始终由宿主掌控，插件只是填充内容。

    与 IPageProvider 相同：控件归宿主所有，懒创建。
*/
class ISettingsPageProvider
{
public:
    virtual ~ISettingsPageProvider() = default;

    virtual QString title() const = 0;

    //! 图标资源名，可为空
    virtual QString iconName() const = 0;

    virtual QWidget* createSettingsPage(QWidget* parent) = 0;
};

} // namespace plugin
} // namespace litetools

Q_DECLARE_INTERFACE(litetools::plugin::ISettingsPageProvider,
                    "com.litetools.plugin.ISettingsPageProvider/1.0")

#endif // LITETOOLS_PLUGIN_ISETTINGS_PAGE_PROVIDER_H
