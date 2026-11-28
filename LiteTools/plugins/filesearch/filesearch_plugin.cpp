#include "filesearch_plugin.h"

#include "filesearch_page.h"

#include "litetools/plugin/IHostContext.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QWidget>

namespace {

const QString kPageId = QStringLiteral("filesearch.search");

litetools::plugin::PluginMetadata readMetadataFromResource()
{
    QFile file(QStringLiteral(":/filesearch/metadata.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return {};
    }
    return litetools::plugin::PluginMetadata::fromJson(document.object());
}

} // namespace

FileSearchPlugin::FileSearchPlugin(QObject* parent)
    : QObject(parent)
{
}

litetools::plugin::PluginMetadata FileSearchPlugin::metadata() const
{
    static const litetools::plugin::PluginMetadata cached = readMetadataFromResource();
    return cached;
}

bool FileSearchPlugin::onInitialize(QString* errorMessage)
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("宿主上下文不可用。");
        }
        return false;
    }

    host->logger()->info(
        QStringLiteral("初始化完成：无索引直接检索（不做索引，按目录实时遍历）。"));
    return true;
}

void FileSearchPlugin::onDeactivate()
{
    if (!m_page.isNull()) {
        m_page->shutdown();
    }
}

void FileSearchPlugin::onShutdown()
{
    if (!m_page.isNull()) {
        m_page->shutdown();
    }
    m_page = nullptr;
}

QList<litetools::plugin::PageDescriptor> FileSearchPlugin::pages() const
{
    litetools::plugin::PageDescriptor page;
    page.id = kPageId;
    page.title = QStringLiteral("文件搜索");
    page.iconName = QStringLiteral("filesearch");
    page.order = 30;
    return { page };
}

QWidget* FileSearchPlugin::createPage(const QString& pageId, QWidget* parent)
{
    if (pageId != kPageId) {
        return nullptr;
    }
    if (!m_page.isNull()) {
        return m_page.data();
    }

    auto* page = new FileSearchPage(parent);
    m_page = page;
    return page;
}
