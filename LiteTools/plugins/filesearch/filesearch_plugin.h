#ifndef LITETOOLS_FILESEARCH_PLUGIN_H
#define LITETOOLS_FILESEARCH_PLUGIN_H

#include <QKeySequence>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>

#include "filesearch_host.h"
#include "filesearch_preferences.h"

#include "litetools/plugin/IPageProvider.h"
#include "litetools/plugin/PluginBase.h"
#include "litetools/plugin/plugin_sdk.h"

class FileSearchPage;
class FileSearchPanel;

/*!
    \brief 文件搜索插件。

    职责：

      · IPageProvider：贡献「文件搜索」页面（完整条件与结果表）；
      · FileSearchHost：页面与快速面板共用的窄接口；
      · 设置持久化：范围、排除项、过滤条件、快捷键都落在 plugin_kv；
      · 全局快捷键（默认 Ctrl+Alt+F）：在光标处唤起快速面板。

    最近使用范围由插件自动维护：每次保存设置时把实际用到的目录并入历史
    （去重、最多 8 条），页面从 preferences() 读取。
*/
class FileSearchPlugin : public QObject,
                         public litetools::plugin::PluginBase,
                         public litetools::plugin::IPageProvider,
                         public FileSearchHost
{
    Q_OBJECT
    // IID 必须手写字面量：moc 不展开宏（见 plugin_version.h）
    Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/2.0" FILE "metadata.json")
    Q_INTERFACES(litetools::plugin::IPlugin litetools::plugin::IPageProvider)

public:
    explicit FileSearchPlugin(QObject* parent = nullptr);

    litetools::plugin::PluginMetadata metadata() const override;

    // ---- IPageProvider
    QList<litetools::plugin::PageDescriptor> pages() const override;
    QWidget* createPage(const QString& pageId, QWidget* parent) override;

    // ---- FileSearchHost
    FileSearchPreferences preferences() const override;
    void setPreferences(const FileSearchPreferences& prefs) override;
    void clearRecentRoots() override;
    void showQuickPanel() override;
    void logSearchSummary(int scanned, int matched, qint64 elapsedMs) override;

    QKeySequence panelHotkey() const override;
    bool setPanelHotkey(const QKeySequence& sequence) override;
    void setHotkeySuspended(bool suspended) override;
    bool hotkeySupported() const override;
    QString hotkeyStatus() const override;

protected:
    bool onInitialize(QString* errorMessage) override;
    void onActivate() override;
    void onDeactivate() override;
    void onShutdown() override;

private:
    void loadPreferences();
    void persistPreferences();

    bool applyHotkey(QString* errorMessage = nullptr);
    void unregisterHotkey();
    void onHotkeyTriggered();
    void showPanel();
    void hidePanel();
    void destroyPanel();

    QPointer<FileSearchPage> m_page;
    FileSearchPanel* m_panel = nullptr;

    FileSearchPreferences m_prefs;
    QKeySequence m_panelHotkey;
    bool m_hotkeyRegistered = false;
    bool m_hotkeySuspended = false;
    QString m_hotkeyStatus;
};

#endif // LITETOOLS_FILESEARCH_PLUGIN_H
