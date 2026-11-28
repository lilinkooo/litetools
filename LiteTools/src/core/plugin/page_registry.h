#ifndef LITETOOLS_CORE_PLUGIN_PAGE_REGISTRY_H
#define LITETOOLS_CORE_PLUGIN_PAGE_REGISTRY_H

#include <QList>
#include <QObject>
#include <QString>

#include "litetools/plugin/page_descriptor.h"

class QWidget;

namespace litetools {

namespace plugin {
class IPageProvider;
}

/*!
    \brief 插件贡献页面的登记表。

    只登记"页面描述 + 提供者指针"，不创建控件；真正创建由
    `createPage()` 在首次进入该页时完成（懒加载，ADR-0002 §2.2）。

    宿主在插件 activate 之后调用 registerProvider()，在 shutdown 之前调用
    unregisterPlugin()；页面顺序由 `PageDescriptor::order` 决定，同序按标题排序。

    \note 步骤 6 只完成注册与查询，导航栏的可视化在步骤 9。
*/
class PageRegistry : public QObject
{
    Q_OBJECT

public:
    struct Page
    {
        QString pluginId;
        plugin::PageDescriptor descriptor;
        plugin::IPageProvider* provider = nullptr;
    };

    explicit PageRegistry(QObject* parent = nullptr);

    //! 登记某个插件的全部页面；重复 id 会被拒绝并记日志
    void registerProvider(const QString& pluginId, plugin::IPageProvider* provider);

    //! 移除某个插件的全部页面
    void unregisterPlugin(const QString& pluginId);

    QList<Page> pages() const;
    const Page* page(const QString& pageId) const;

    //! 首次进入页面时创建控件；页面不存在或插件返回 nullptr 时返回 nullptr
    QWidget* createPage(const QString& pageId, QWidget* parent = nullptr);

signals:
    void pagesChanged();

private:
    void sortPages();

    QList<Page> m_pages;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PLUGIN_PAGE_REGISTRY_H
