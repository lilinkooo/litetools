#include "clipboard_plugin.h"

#include "clipboard_panel.h"

#include "litetools/plugin/IHostContext.h"

#include <QClipboard>
#include <QCryptographicHash>
#include <QCursor>
#include <QDateTime>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QTimer>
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

    const QString hotkeyText = host->storage()
                                   ->value(QStringLiteral("hotkey/panel"),
                                           QStringLiteral("Ctrl+Alt+V"))
                                   .toString();
    m_panelHotkey = QKeySequence::fromString(hotkeyText, QKeySequence::PortableText);

    host->logger()->info(
        QStringLiteral("初始化完成：上限 %1 条，忽略连续重复=%2，监听=%3，唤出快捷键=%4")
            .arg(m_maxItems)
            .arg(m_ignoreDuplicates ? QStringLiteral("是") : QStringLiteral("否"))
            .arg(m_monitoringEnabled ? QStringLiteral("是") : QStringLiteral("否"))
            .arg(m_panelHotkey.isEmpty()
                     ? QStringLiteral("（未设置）")
                     : m_panelHotkey.toString(QKeySequence::NativeText)));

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

    applyHotkey(nullptr);
}

void ClipboardPlugin::onDeactivate()
{
    unregisterHotkey();
    hidePanel();
    stop();
}

void ClipboardPlugin::onShutdown()
{
    unregisterHotkey();
    stop();
    hidePanel();

    delete m_panel;
    m_panel = nullptr;

    if (!m_page.isNull()) {
        m_page->detachHost();
    }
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

QList<ClipboardEntry> ClipboardPlugin::entries(const QString& search, int limit) const
{
    if (!m_repository) {
        return {};
    }

    const int effective = (limit > 0) ? std::min(limit, m_maxItems) : m_maxItems;
    return m_repository->entries(search, effective);
}

void ClipboardPlugin::copyEntry(qint64 id)
{
    if (!m_repository) {
        return;
    }

    const QString text = m_repository->textById(id);
    if (text.isEmpty() || !copyTextToClipboard(text)) {
        return;
    }

    if (litetools::plugin::IHostContext* host = hostContext()) {
        host->notifier()->notify(QStringLiteral("剪贴板"),
                                 QStringLiteral("已复制到剪贴板"),
                                 litetools::plugin::NotificationLevel::Success);
    }
}

bool ClipboardPlugin::copyTextToClipboard(const QString& text)
{
    QClipboard* clipboard = QGuiApplication::clipboard();
    if (clipboard == nullptr) {
        return false;
    }

    // 自己写剪贴板时抑制采集，避免把"复制历史记录"又记成一条新记录
    m_suppressCapture = true;
    clipboard->setText(text);
    m_suppressCapture = false;

    m_lastHash = QString::fromLatin1(
        QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha1).toHex());
    return true;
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

bool ClipboardPlugin::applyHotkey(QString* errorMessage)
{
    unregisterHotkey();
    m_hotkeyStatus.clear();

    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr || host->globalShortcut() == nullptr) {
        m_hotkeyStatus = QStringLiteral("宿主未提供全局快捷键服务");
        if (errorMessage != nullptr) {
            *errorMessage = m_hotkeyStatus;
        }
        return false;
    }

    if (m_hotkeySuspended) {
        m_hotkeyStatus = QStringLiteral("编辑中：快捷键已暂停");
        return true;
    }

    if (m_panelHotkey.isEmpty()) {
        m_hotkeyStatus = QStringLiteral("未设置（已禁用）");
        host->logger()->info(QStringLiteral("唤出快捷键为空，跳过全局快捷键注册。"));
        return true;
    }

    if (!host->globalShortcut()->isSupported()) {
        m_hotkeyStatus = QStringLiteral("当前会话不支持全局快捷键");
        if (errorMessage != nullptr) {
            *errorMessage = m_hotkeyStatus;
        }
        host->logger()->info(QStringLiteral("当前平台不支持全局快捷键，%1 未注册。")
                                 .arg(m_panelHotkey.toString(QKeySequence::NativeText)));
        return false;
    }

    QString error;
    if (!host->globalShortcut()->registerShortcut(
            m_panelHotkey, [this]() { onHotkeyTriggered(); }, &error)) {
        m_hotkeyStatus = QStringLiteral("注册失败：%1").arg(error);
        if (errorMessage != nullptr) {
            *errorMessage = error;
        }
        host->logger()->warn(QStringLiteral("全局快捷键 %1 注册失败：%2")
                                 .arg(m_panelHotkey.toString(QKeySequence::NativeText), error));
        return false;
    }

    m_hotkeyRegistered = true;
    m_hotkeyStatus = QStringLiteral("已注册：%1（%2）")
                         .arg(m_panelHotkey.toString(QKeySequence::NativeText),
                              host->globalShortcut()->backendName());
    host->logger()->info(QStringLiteral("已注册全局快捷键 %1（后端 %2）。")
                             .arg(m_panelHotkey.toString(QKeySequence::NativeText),
                                  host->globalShortcut()->backendName()));
    return true;
}

bool ClipboardPlugin::setPanelHotkey(const QKeySequence& sequence)
{
    if (sequence == m_panelHotkey && m_hotkeyRegistered) {
        return true;
    }

    const QKeySequence previous = m_panelHotkey;
    m_panelHotkey = sequence;
    persistSetting(QStringLiteral("hotkey/panel"),
                   sequence.toString(QKeySequence::PortableText));

    QString failure;
    if (applyHotkey(&failure)) {
        return true;
    }

    // 新组合不可用：回滚到修改前的快捷键，避免用户"改一次就彻底没了"
    m_panelHotkey = previous;
    persistSetting(QStringLiteral("hotkey/panel"),
                   previous.toString(QKeySequence::PortableText));
    applyHotkey(nullptr);
    m_hotkeyStatus = QStringLiteral("修改失败（已恢复原快捷键）：%1").arg(failure);

    if (litetools::plugin::IHostContext* host = hostContext()) {
        host->notifier()->notify(QStringLiteral("剪贴板"),
                                 QStringLiteral("快捷键修改失败：%1").arg(failure),
                                 litetools::plugin::NotificationLevel::Warning);
    }
    return false;
}

void ClipboardPlugin::setHotkeySuspended(bool suspended)
{
    if (m_hotkeySuspended == suspended) {
        return;
    }

    m_hotkeySuspended = suspended;
    applyHotkey(nullptr);
}

QKeySequence ClipboardPlugin::panelHotkey() const
{
    return m_panelHotkey;
}

QString ClipboardPlugin::hotkeyStatus() const
{
    return m_hotkeyStatus;
}

bool ClipboardPlugin::hotkeySupported() const
{
    litetools::plugin::IHostContext* host = hostContext();
    return (host != nullptr) && (host->globalShortcut() != nullptr)
           && host->globalShortcut()->isSupported();
}

void ClipboardPlugin::showQuickPanel()
{
    showPanel(false);
}

void ClipboardPlugin::unregisterHotkey()
{
    if (!m_hotkeyRegistered) {
        return;
    }
    m_hotkeyRegistered = false;

    litetools::plugin::IHostContext* host = hostContext();
    if (host != nullptr && host->globalShortcut() != nullptr) {
        host->globalShortcut()->unregisterShortcut();
        host->logger()->info(QStringLiteral("已注销全局快捷键。"));
    }
}

void ClipboardPlugin::onHotkeyTriggered()
{
    if (hostContext() == nullptr) {
        return;
    }

    // 与系统剪贴板一致的开关行为：面板已打开时再按一次就收起
    if (m_panel != nullptr && m_panel->isVisible()) {
        m_panel->hide();
        return;
    }

    showPanel();
}

void ClipboardPlugin::showPanel(bool allowPaste)
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr || !m_repository) {
        return;
    }

    const bool platformPaste = (host->inputInjector() != nullptr)
                               && host->inputInjector()->isPasteSupported();

    if (m_panel == nullptr) {
        m_panel = new ClipboardPanel(this, platformPaste && allowPaste);
        connect(m_panel, &ClipboardPanel::entryAccepted,
                this, &ClipboardPlugin::onPanelAccepted);
    }
    m_panel->setPasteSupported(platformPaste && allowPaste);

    // 面板显示后会抢走焦点，必须先记录"唤起前的前台窗口"；
    // 从页面手动打开时没有外部目标窗口，只复制不粘贴。
    m_panelTarget = (allowPaste && host->inputInjector() != nullptr)
                        ? host->inputInjector()->captureForegroundWindow()
                        : 0;

    m_panel->popupAt(QCursor::pos());

    host->logger()->info(QStringLiteral("剪贴板面板已唤起（目标窗口%1）。")
                             .arg(m_panelTarget != 0 ? QStringLiteral("已记录")
                                                     : QStringLiteral("未知")));
}

void ClipboardPlugin::hidePanel()
{
    if (m_panel != nullptr) {
        m_panel->hide();
    }
}

void ClipboardPlugin::onPanelAccepted(qint64 id, bool paste)
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr || !m_repository) {
        return;
    }

    const QString text = m_repository->textById(id);
    if (text.isEmpty() || !copyTextToClipboard(text)) {
        return;
    }

    if (!paste) {
        host->logger()->info(QStringLiteral("面板选择：已复制到剪贴板（仅复制）。"));
        return;
    }

    litetools::plugin::IInputInjector* injector = host->inputInjector();
    if (injector == nullptr || !injector->isPasteSupported()) {
        host->logger()->info(
            QStringLiteral("面板选择：当前会话不支持自动粘贴，已仅复制。"));
        return;
    }

    if (m_panelTarget == 0) {
        host->logger()->info(
            QStringLiteral("面板选择：没有可粘贴的目标窗口，已仅复制。"));
        return;
    }

    if (!injector->restoreForegroundWindow(m_panelTarget)) {
        host->logger()->warn(
            QStringLiteral("面板选择：无法恢复目标窗口焦点，已仅复制。"));
        return;
    }

    m_panelTarget = 0;

    host->logger()->info(QStringLiteral("面板选择：已恢复目标窗口，准备注入 Ctrl+V。"));
    QTimer::singleShot(120, this, [this]() {
        litetools::plugin::IHostContext* current = hostContext();
        if (current == nullptr || current->inputInjector() == nullptr) {
            return;
        }
        const bool injected = current->inputInjector()->sendPaste();
        current->logger()->info(injected ? QStringLiteral("已注入 Ctrl+V。")
                                         : QStringLiteral("注入 Ctrl+V 失败。"));
    });
}
