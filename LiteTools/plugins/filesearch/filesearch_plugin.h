#ifndef LITETOOLS_FILESEARCH_PLUGIN_H
#define LITETOOLS_FILESEARCH_PLUGIN_H

#include <QKeySequence>
#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>

#include "filesearch_host.h"

#include "litetools/plugin/IPageProvider.h"
#include "litetools/plugin/PluginBase.h"
#include "litetools/plugin/plugin_sdk.h"

class FileSearchPage;
class FileSearchPanel;

/*!
    \brief 文件搜索插件。

    两个角色：

      · IPageProvider：贡献「文件搜索」页面（完整条件与结果表）；
      · FileSearchHost：页面与快速面板之间的窄接口（搜索范围、快捷键状态）。

    全局快捷键（默认 Ctrl+Alt+F）唤起光标处的快速面板；面板与页面各自
    持有一个检索引擎，互不干扰。快捷键注册失败不影响页面内搜索。

    \note 快捷键会持久化到 `hotkey/panel`；搜索范围的持久化与多根目录
          留在阶段 3。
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
    QString searchRoot() const override;
    void setSearchRoot(const QString& root) override;
    void showQuickPanel() override;
    QString hotkeyStatus() const override;

protected:
    bool onInitialize(QString* errorMessage) override;
    void onActivate() override;
    void onDeactivate() override;
    void onShutdown() override;

private:
    bool applyHotkey(QString* errorMessage = nullptr);
    void unregisterHotkey();
    void onHotkeyTriggered();
    void showPanel();
    void hidePanel();
    void destroyPanel();
    void persistSetting(const QString& key, const QVariant& value);

    QPointer<FileSearchPage> m_page;
    FileSearchPanel* m_panel = nullptr;

    QString m_searchRoot;
    QKeySequence m_panelHotkey;
    bool m_hotkeyRegistered = false;
    QString m_hotkeyStatus;
};

#endif // LITETOOLS_FILESEARCH_PLUGIN_H
