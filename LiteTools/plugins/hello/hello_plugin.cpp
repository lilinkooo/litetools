#include "hello_plugin.h"

#include "litetools/plugin/IHostContext.h"

#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>
#include <QVariantMap>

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

    litetools::plugin::ILogger* logger = host->logger();
    if (logger != nullptr) {
        logger->info(QStringLiteral("示例插件初始化完成。"));
    }

    // 自检：事件总线（订阅 -> 立即发布 -> 退订），用于验证宿主通信链路
    litetools::plugin::IEventBus* bus = host->events();
    if (bus != nullptr && logger != nullptr) {
        const int subscriptionId = bus->subscribe(
            QStringLiteral("hello/ping"),
            [logger](const QString& topic, const QVariantMap& payload) {
                logger->info(QStringLiteral("事件总线自检：%1 -> %2")
                                 .arg(topic, payload.value(QStringLiteral("source")).toString()));
            });
        bus->publish(QStringLiteral("hello/ping"),
                     {{QStringLiteral("source"), QStringLiteral("hello")}});
        bus->unsubscribe(subscriptionId);
    }

    // 自检：插件私有存储（KV 写入后读回）
    litetools::plugin::IStorage* storage = host->storage();
    if (storage != nullptr && logger != nullptr) {
        const QString now = QDateTime::currentDateTime().toString(Qt::ISODate);
        storage->setValue(QStringLiteral("lastStartAt"), now);
        logger->info(QStringLiteral("插件存储自检：lastStartAt=%1，数据目录=%2")
                         .arg(storage->value(QStringLiteral("lastStartAt")).toString(),
                              host->pluginDataDir()));
    }

    // 自检：宿主通知通道（应当以 Toast 出现在主窗口底部）
    if (host->notifier() != nullptr) {
        host->notifier()->notify(QStringLiteral("示例插件"),
                                 QStringLiteral("初始化完成，可从左侧导航打开页面。"),
                                 litetools::plugin::NotificationLevel::Success);
    }

    return true;
}
