#ifndef LITETOOLS_CLIPBOARD_PLUGIN_H
#define LITETOOLS_CLIPBOARD_PLUGIN_H

#include <QKeySequence>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariant>

#include <memory>

#include "clipboard_page.h"
#include "clipboard_repository.h"

#include "litetools/plugin/IBackgroundService.h"
#include "litetools/plugin/IPageProvider.h"
#include "litetools/plugin/PluginBase.h"
#include "litetools/plugin/plugin_sdk.h"

class ClipboardPanel;

/*!
    \brief 剪贴板历史插件。

    四个角色：

      · IBackgroundService：监听 QClipboard::dataChanged，写入历史；
      · IPageProvider：贡献"剪贴板"页面（搜索 / 置顶 / 删除 / 复制回剪贴板）；
      · ClipboardPageHost：页面与快速面板之间的窄接口，避免 UI 依赖插件类；
      · 全局快捷键的使用者：activate() 时向宿主注册（默认 Ctrl+Alt+V），
        触发后在光标处弹出快速面板；选中记录后经 IInputInjector
        把内容粘贴回唤起前的窗口。

    平台提示：Wayland 下应用失焦时通常读不到系统剪贴板，记录会不全；
    全局快捷键与自动粘贴在 Wayland 下不可用（宿主会返回明确原因）。
    插件不伪造支持，只在日志与面板提示中说明，真正的开关留给用户。
*/
class ClipboardPlugin : public QObject,
                        public litetools::plugin::PluginBase,
                        public litetools::plugin::IPageProvider,
                        public litetools::plugin::IBackgroundService,
                        public ClipboardPageHost
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/2.0" FILE "metadata.json")
    Q_INTERFACES(litetools::plugin::IPlugin
                 litetools::plugin::IPageProvider
                 litetools::plugin::IBackgroundService)

public:
    explicit ClipboardPlugin(QObject* parent = nullptr);

    litetools::plugin::PluginMetadata metadata() const override;

    // ---- IPageProvider
    QList<litetools::plugin::PageDescriptor> pages() const override;
    QWidget* createPage(const QString& pageId, QWidget* parent) override;

    // ---- IBackgroundService
    bool start(QString* errorMessage) override;
    void stop() override;

    // ---- ClipboardPageHost
    QList<ClipboardEntry> entries(const QString& search, int limit = 0) const override;
    void copyEntry(qint64 id) override;
    void setPinned(qint64 id, bool pinned) override;
    void removeEntry(qint64 id) override;
    void clearAll() override;

    int maxItems() const override;
    void setMaxItems(int value) override;
    bool ignoreDuplicates() const override;
    void setIgnoreDuplicates(bool ignore) override;
    bool monitoring() const override;
    void setMonitoring(bool enabled) override;

    QKeySequence panelHotkey() const override;
    bool setPanelHotkey(const QKeySequence& sequence) override;
    void setHotkeySuspended(bool suspended) override;
    QString hotkeyStatus() const override;
    bool hotkeySupported() const override;
    void showQuickPanel() override;

protected:
    bool onInitialize(QString* errorMessage) override;
    void onActivate() override;
    void onDeactivate() override;
    void onShutdown() override;

private:
    void onClipboardChanged();
    void notifyPageChanged();
    void persistSetting(const QString& key, const QVariant& value);

    bool applyHotkey(QString* errorMessage = nullptr);
    void unregisterHotkey();
    void onHotkeyTriggered();
    void showPanel(bool allowPaste = true);
    void hidePanel();
    void onPanelAccepted(qint64 id, bool paste);
    bool copyTextToClipboard(const QString& text);

    std::unique_ptr<ClipboardRepository> m_repository;
    QPointer<ClipboardPage> m_page;
    ClipboardPanel* m_panel = nullptr;

    //! 唤起面板前记录的前台窗口（不透明句柄，仅本次流程有效）
    quintptr m_panelTarget = 0;

    bool m_monitoring = false;
    bool m_monitoringEnabled = true;
    bool m_ignoreDuplicates = true;
    int m_maxItems = 500;

    //! 唤起快速面板的全局快捷键（设置键 hotkey/panel）
    QKeySequence m_panelHotkey;
    bool m_hotkeyRegistered = false;
    bool m_hotkeySuspended = false;
    QString m_hotkeyStatus;

    //! 由插件写剪贴板时置位，避免把自己的写入又记一条
    bool m_suppressCapture = false;
    QString m_lastHash;
    QMetaObject::Connection m_clipboardConnection;
};

#endif // LITETOOLS_CLIPBOARD_PLUGIN_H
