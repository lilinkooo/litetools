#ifndef LITETOOLS_PLUGIN_IPAGE_PROVIDER_H
#define LITETOOLS_PLUGIN_IPAGE_PROVIDER_H

#include <QList>
#include <QString>
#include <QtPlugin>

#include "page_descriptor.h"

class QWidget;

namespace litetools {
namespace plugin {

/*!
    \brief 可选能力：向主界面导航贡献页面。

    懒加载约定：宿主先调用 `pages()` 构建导航，**首次进入某个页面时**才调用
    `createPage()`。因此 `createPage()` 里可以放心做较重的控件初始化。

    返回的 QWidget 归宿主所有（宿主负责销毁）；插件可以在 `shutdown()` 里
    断开自己挂到该控件上的信号，但不得 delete 它。
*/
class IPageProvider
{
public:
    virtual ~IPageProvider() = default;

    virtual QList<PageDescriptor> pages() const = 0;

    //! 创建页面控件；未知 pageId 返回 nullptr，parent 用于确定父子关系
    virtual QWidget* createPage(const QString& pageId, QWidget* parent) = 0;
};

} // namespace plugin
} // namespace litetools

Q_DECLARE_INTERFACE(litetools::plugin::IPageProvider,
                    "com.litetools.plugin.IPageProvider/1.0")

#endif // LITETOOLS_PLUGIN_IPAGE_PROVIDER_H
