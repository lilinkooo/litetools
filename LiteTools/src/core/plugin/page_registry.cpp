#include "plugin/page_registry.h"

#include "log/logger.h"

#include "litetools/plugin/IPageProvider.h"

#include <QWidget>

#include <algorithm>

namespace litetools {
namespace {

const QString kLogCategory = QStringLiteral("lt.plugin.pages");

} // namespace

PageRegistry::PageRegistry(QObject* parent)
    : QObject(parent)
{
}

void PageRegistry::registerProvider(const QString& pluginId, plugin::IPageProvider* provider)
{
    if (provider == nullptr) {
        return;
    }

    // 同一插件重复激活时先清掉旧登记，避免页面翻倍
    unregisterPlugin(pluginId);

    const QList<plugin::PageDescriptor> descriptors = provider->pages();
    for (const plugin::PageDescriptor& descriptor : descriptors) {
        if (descriptor.id.isEmpty()) {
            logWarn(kLogCategory,
                    QStringLiteral("插件 %1 提供了没有 id 的页面，已忽略").arg(pluginId));
            continue;
        }
        if (page(descriptor.id) != nullptr) {
            logWarn(kLogCategory,
                    QStringLiteral("页面 id 重复：%1（插件 %2），已忽略")
                        .arg(descriptor.id, pluginId));
            continue;
        }

        Page page;
        page.pluginId = pluginId;
        page.descriptor = descriptor;
        page.provider = provider;
        m_pages.append(page);
    }

    sortPages();
    emit pagesChanged();
}

void PageRegistry::unregisterPlugin(const QString& pluginId)
{
    const int before = m_pages.size();
    for (int index = m_pages.size() - 1; index >= 0; --index) {
        if (m_pages.at(index).pluginId == pluginId) {
            m_pages.removeAt(index);
        }
    }
    if (m_pages.size() != before) {
        emit pagesChanged();
    }
}

QList<PageRegistry::Page> PageRegistry::pages() const
{
    return m_pages;
}

const PageRegistry::Page* PageRegistry::page(const QString& pageId) const
{
    for (const Page& page : m_pages) {
        if (page.descriptor.id == pageId) {
            return &page;
        }
    }
    return nullptr;
}

QWidget* PageRegistry::createPage(const QString& pageId, QWidget* parent)
{
    const auto it = std::find_if(
        m_pages.constBegin(), m_pages.constEnd(),
        [&pageId](const Page& page) { return page.descriptor.id == pageId; });

    if (it == m_pages.constEnd() || it->provider == nullptr) {
        return nullptr;
    }

    QWidget* widget = it->provider->createPage(pageId, parent);
    if (widget == nullptr) {
        logWarn(kLogCategory,
                QStringLiteral("插件 %1 未能创建页面 %2").arg(it->pluginId, pageId));
    }
    return widget;
}

void PageRegistry::sortPages()
{
    std::stable_sort(m_pages.begin(), m_pages.end(),
                     [](const Page& left, const Page& right) {
                         if (left.descriptor.order != right.descriptor.order) {
                             return left.descriptor.order < right.descriptor.order;
                         }
                         return left.descriptor.title < right.descriptor.title;
                     });
}

} // namespace litetools
