#include "hello_plugin.h"

#include "litetools/plugin/IHostContext.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>

namespace {

const QString kPageId = QStringLiteral("hello");

/*!
    从 qrc 读取与 Q_PLUGIN_METADATA 同一份 metadata.json。

    这样"静态元数据"与"运行期 metadata()"只有一个真来源，不会漂移。
*/
litetools::plugin::PluginMetadata readMetadataFromResource()
{
    QFile file(QStringLiteral(":/hello/metadata.json"));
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

HelloPlugin::HelloPlugin(QObject* parent)
    : QObject(parent)
{
}

litetools::plugin::PluginMetadata HelloPlugin::metadata() const
{
    // 元数据在进程内不变，解析一次即可
    static const litetools::plugin::PluginMetadata cached = readMetadataFromResource();
    return cached;
}

QList<litetools::plugin::PageDescriptor> HelloPlugin::pages() const
{
    litetools::plugin::PageDescriptor page;
    page.id = kPageId;
    page.title = QStringLiteral("示例");
    page.iconName = QStringLiteral("hello");
    page.order = 900;
    return { page };
}

QWidget* HelloPlugin::createPage(const QString& pageId, QWidget* parent)
{
    if (pageId != kPageId) {
        return nullptr;
    }

    auto* label = new QLabel(QStringLiteral("Hello from LiteTools 示例插件"), parent);
    label->setAlignment(Qt::AlignCenter);
    return label;
}

bool HelloPlugin::onInitialize(QString* errorMessage)
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("宿主上下文为空。");
        }
        return false;
    }

    if (host->logger() != nullptr) {
        host->logger()->info(
            QStringLiteral("示例插件初始化完成（步骤 4 尚未接入加载器，本次不会被宿主调用）。"));
    }
    return true;
}
