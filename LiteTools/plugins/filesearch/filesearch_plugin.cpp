#include "filesearch_plugin.h"

#include "filesearch_panel.h"
#include "filesearch_page.h"

#include "litetools/plugin/IHostContext.h"

#include <QCursor>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QWidget>

namespace {

const QString kPageId = QStringLiteral("filesearch.search");
const QString kDefaultHotkey = QStringLiteral("Ctrl+Alt+F");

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

    const QString hotkeyText =
        host->storage()->value(QStringLiteral("hotkey/panel"), kDefaultHotkey).toString();
    m_panelHotkey = QKeySequence::fromString(hotkeyText, QKeySequence::PortableText);

    // 阶段 2 先以用户主目录兜底；阶段 3 会把范围持久化到 settings
    m_searchRoot = QDir::homePath();

    host->logger()->info(
        QStringLiteral("初始化完成：无索引直接检索，默认范围 %1，唤出快捷键 %2。")
            .arg(QDir::toNativeSeparators(m_searchRoot),
                 m_panelHotkey.isEmpty() ? QStringLiteral("（未设置）")
                                         : m_panelHotkey.toString(QKeySequence::NativeText)));
    return true;
}

void FileSearchPlugin::onActivate()
{
    applyHotkey(nullptr);
}

void FileSearchPlugin::onDeactivate()
{
    unregisterHotkey();
    hidePanel();
}

void FileSearchPlugin::onShutdown()
{
    unregisterHotkey();
    destroyPanel();

    if (!m_page.isNull()) {
        m_page->detachHost();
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

    auto* page = new FileSearchPage(this, parent);
    m_page = page;
    return page;
}

// ---------------------------------------------------------------------------
// FileSearchHost
// ---------------------------------------------------------------------------

QString FileSearchPlugin::searchRoot() const
{
    return m_searchRoot;
}

void FileSearchPlugin::setSearchRoot(const QString& root)
{
    if (!root.isEmpty()) {
        m_searchRoot = root;
    }
}

void FileSearchPlugin::showQuickPanel()
{
    // 从页面按钮打开：没有外部目标窗口，面板只做检索与打开
    showPanel();
}

QString FileSearchPlugin::hotkeyStatus() const
{
    return m_hotkeyStatus;
}

// ---------------------------------------------------------------------------
// 全局快捷键与面板
// ---------------------------------------------------------------------------

bool FileSearchPlugin::applyHotkey(QString* errorMessage)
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

void FileSearchPlugin::unregisterHotkey()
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

void FileSearchPlugin::onHotkeyTriggered()
{
    if (hostContext() == nullptr) {
        return;
    }

    // 与剪贴板面板一致的开关行为：面板已打开时再按一次收起
    if (m_panel != nullptr && m_panel->isVisible()) {
        m_panel->hide();
        return;
    }

    showPanel();
}

void FileSearchPlugin::showPanel()
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host == nullptr) {
        return;
    }

    if (m_panel == nullptr) {
        m_panel = new FileSearchPanel(this);
    }

    m_panel->popupAt(QCursor::pos());
    host->logger()->info(QStringLiteral("文件搜索面板已唤起（范围 %1）。")
                             .arg(QDir::toNativeSeparators(m_searchRoot)));
}

void FileSearchPlugin::hidePanel()
{
    if (m_panel != nullptr) {
        m_panel->hide();
    }
}

void FileSearchPlugin::destroyPanel()
{
    if (m_panel == nullptr) {
        return;
    }

    m_panel->shutdown();
    delete m_panel;
    m_panel = nullptr;
}

void FileSearchPlugin::persistSetting(const QString& key, const QVariant& value)
{
    litetools::plugin::IHostContext* host = hostContext();
    if (host != nullptr && host->storage() != nullptr) {
        host->storage()->setValue(key, value);
    }
}
