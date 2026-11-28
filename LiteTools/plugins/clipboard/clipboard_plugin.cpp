#include "clipboard_plugin.h"

#include "litetools/plugin/IHostContext.h"

#include <QClipboard>
#include <QCryptographicHash>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QWidget>
#include <QtGlobal>

#include <algorithm>

namespace {

const QString kPageId = QStringLiteral("clipboard.history");
const QString kLogPrefix = QStringLiteral("[clipboard] ");

litetools::plugin::PluginMetadata readMetadataFromResource()
{
    QFile file(QStringLiteral(":/clipboard/metadata.json"));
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

ClipboardPlugin::ClipboardPlugin(QObject* parent)
    : QObject(parent)
{
}

litetools::plugin::PluginMetadata ClipboardPlugin::metadata() const
{
    static const litetools::plugin::PluginMetadata cached = readMetadataFromResource();
    return cached;
}

bool ClipboardPlugin::onInitialize(QString* errorMessage)
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr || host->storage() == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("宿主存储不可用。");
        }
        return false;
    }

    m_repository = std::make_unique<ClipboardRepository>(
        host->storage(), host->storage()->scopedTableName(QStringLiteral("items")));

    if (!m_repository->ensureSchema(errorMessage)) {
        m_repository.reset();
        return false;
    }

    m_maxItems = std::clamp(
        host->storage()->value(QStringLiteral("maxItems"), 500).toInt(), 10, 2000);
    m_ignoreDuplicates =
        host->storage()->value(QStringLiteral("ignoreDuplicates"), true).toBool();
    m_monitoringEnabled =
        host->storage()->value(QStringLiteral("monitoring"), true).toBool();

    host->logger()->info(
        QStringLiteral("初始化完成：上限 %1 条，忽略连续重复=%2，监听=%3")
            .arg(m_maxItems)
            .arg(m_ignoreDuplicates ? QStringLiteral("是") : QStringLiteral("否"))
            .arg(m_monitoringEnabled ? QStringLiteral("是") : QStringLiteral("否")));

#if defined(Q_OS_LINUX)
    if (qEnvironmentVariable("WAYLAND_DISPLAY").isEmpty() == false
        || qEnvironmentVariable("XDG_SESSION_TYPE") == QLatin1String("wayland")) {
        host->logger()->warn(
            QStringLiteral("检测到 Wayland 会话：应用失焦时可能无法读取系统剪贴板，"
                           "历史记录会不完整。"));
    }
#endif

    return true;
}

void ClipboardPlugin::onActivate()
{
    if (m_monitoringEnabled) {
        QString error;
        if (!start(&error)) {
            if (litetools::plugin::IHostContext* host = hostContext()) {
                host->logger()->warn(QStringLiteral("启动剪贴板监听失败：%1").arg(error));
            }
        }
    }
}

void ClipboardPlugin::onDeactivate()
{
    stop();
}

void ClipboardPlugin::onShutdown()
{
    stop();
    m_page = nullptr;
    m_repository.reset();
}

QList<litetools::plugin::PageDescriptor> ClipboardPlugin::pages() const
{
    litetools::plugin::PageDescriptor page;
    page.id = kPageId;
    page.title = QStringLiteral("剪贴板");
    page.iconName = QStringLiteral("clipboard");
    page.order = 20;
    return { page };
}

QWidget* ClipboardPlugin::createPage(const QString& pageId, QWidget* parent)
{
    if (pageId != kPageId) {
        return nullptr;
    }
    if (!m_page.isNull()) {
        return m_page.data();
    }

    auto* page = new ClipboardPage(this, parent);
    m_page = page;
    return page;
}

bool ClipboardPlugin::start(QString* errorMessage)
{
    if (m_monitoring) {
        return true;
    }

    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("系统剪贴板不可用。");
        }
        return false;
    }

    m_clipboardConnection = connect(clipboard, &QClipboard::dataChanged,
                                    this, &ClipboardPlugin::onClipboardChanged);
    m_monitoring = true;

    if (litetools::plugin::IHostContext* host = hostContext()) {
        host->logger()->info(QStringLiteral("开始监听剪贴板。"));
    }
    return true;
}

void ClipboardPlugin::stop()
{
    if (!m_monitoring) {
        return;
    }

    disconnect(m_clipboardConnection);
    m_monitoring = false;

    if (litetools::plugin::IHostContext* host = hostContext()) {
        host->logger()->info(QStringLiteral("停止监听剪贴板。"));
    }
}

void ClipboardPlugin::onClipboardChanged()
{
    if (!m_monitoring || m_suppressCapture || !m_repository) {
        return;
    }

    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard == nullptr) {
        return;
    }

    const QString text = clipboard->text();
    if (text.isEmpty()) {
        return;
    }

    const QString hash = QString::fromLatin1(
        QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex());

    if (m_ignoreDuplicates && (hash == m_lastHash)) {
        return;
    }
    m_lastHash = hash;

    QString error;
    if (!m_repository->insertText(text, hash, &error)) {
        if (litetools::plugin::IHostContext* host = hostContext()) {
            host->logger()->warn(QStringLiteral("写入剪贴板历史失败：%1").arg(error));
        }
        return;
    }

    m_repository->enforceLimit(m_maxItems);

    if (litetools::plugin::IHostContext* host = hostContext()) {
        if (host->events() != nullptr) {
            // 事件不携带正文，避免隐私内容进入订阅方日志
            host->events()->publish(
                QStringLiteral("clipboard/itemAdded"),
                {{QStringLiteral("length"), text.size()},
                 {QStringLiteral("hashPrefix"), hash.left(8)}});
        }
    }

    notifyPageChanged();
}

QList<ClipboardEntry> ClipboardPlugin::entries(const QString& search) const
{
    if (!m_repository) {
        return {};
    }
    return m_repository->entries(search, m_maxItems);
}

void ClipboardPlugin::copyEntry(qint64 id)
{
    if (!m_repository) {
        return;
    }

    const QString text = m_repository->textById(id);
    if (text.isEmpty()) {
        return;
    }

    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard == nullptr) {
        return;
    }

    m_suppressCapture = true;
    clipboard->setText(text);
    m_suppressCapture = false;

    m_lastHash = QString::fromLatin1(
        QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex());

    if (litetools::plugin::IHostContext* host = hostContext()) {
        host->notifier()->notify(QStringLiteral("剪贴板"),
                                 QStringLiteral("已复制到剪贴板"),
                                 litetools::plugin::NotificationLevel::Success);
    }
}

void ClipboardPlugin::setPinned(qint64 id, bool pinned)
{
    if (m_repository) {
        m_repository->setPinned(id, pinned);
    }
}

void ClipboardPlugin::removeEntry(qint64 id)
{
    if (m_repository) {
        m_repository->remove(id);
    }
}

void ClipboardPlugin::clearAll()
{
    if (m_repository) {
        m_repository->clearAll();
    }
    m_lastHash.clear();
    notifyPageChanged();
}

int ClipboardPlugin::maxItems() const
{
    return m_maxItems;
}

void ClipboardPlugin::setMaxItems(int value)
{
    const int clamped = std::clamp(value, 10, 2000);
    if (clamped == m_maxItems) {
        return;
    }

    m_maxItems = clamped;
    persistSetting(QStringLiteral("maxItems"), m_maxItems);

    if (m_repository) {
        m_repository->enforceLimit(m_maxItems);
    }
    notifyPageChanged();
}

bool ClipboardPlugin::ignoreDuplicates() const
{
    return m_ignoreDuplicates;
}

void ClipboardPlugin::setIgnoreDuplicates(bool ignore)
{
    if (m_ignoreDuplicates == ignore) {
        return;
    }
    m_ignoreDuplicates = ignore;
    persistSetting(QStringLiteral("ignoreDuplicates"), ignore);
}

bool ClipboardPlugin::monitoring() const
{
    return m_monitoringEnabled;
}

void ClipboardPlugin::setMonitoring(bool enabled)
{
    if (m_monitoringEnabled == enabled) {
        return;
    }

    m_monitoringEnabled = enabled;
    persistSetting(QStringLiteral("monitoring"), enabled);

    if (enabled) {
        QString error;
        if (!start(&error)) {
            if (litetools::plugin::IHostContext* host = hostContext()) {
                host->logger()->warn(QStringLiteral("启动剪贴板监听失败：%1").arg(error));
            }
        }
    } else {
        stop();
    }
}

void ClipboardPlugin::notifyPageChanged()
{
    if (!m_page.isNull()) {
        m_page->refresh();
    }
}

void ClipboardPlugin::persistSetting(const QString& key, const QVariant& value)
{
    if (litetools::plugin::IHostContext* host = hostContext()) {
        if (host->storage() != nullptr) {
            host->storage()->setValue(key, value);
        }
    }
}
