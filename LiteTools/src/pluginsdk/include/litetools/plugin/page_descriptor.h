#ifndef LITETOOLS_PLUGIN_PAGE_DESCRIPTOR_H
#define LITETOOLS_PLUGIN_PAGE_DESCRIPTOR_H

#include <QString>

namespace litetools {
namespace plugin {

/*!
    \brief 插件贡献给宿主导航的一个页面描述。

    宿主用这些字段构建导航项，真正的 QWidget 由
    IPageProvider::createPage() 在**首次进入该页时**才创建（懒加载）。
*/
struct PageDescriptor
{
    //! 页面唯一标识，在插件内部唯一即可；建议形如 "clipboard.history"
    QString id;

    //! 导航上显示的名字（应由插件提供已翻译文本）
    QString title;

    //! 图标资源名（如 "clipboard"），由宿主 IconService 解析；可为空
    QString iconName;

    //! 排序权重，越小越靠前；默认 100
    int order = 100;
};

} // namespace plugin
} // namespace litetools

#endif // LITETOOLS_PLUGIN_PAGE_DESCRIPTOR_H
