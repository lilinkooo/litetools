#ifndef LITETOOLS_CLIPBOARD_PLUGIN_H
#define LITETOOLS_CLIPBOARD_PLUGIN_H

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

/*!
    \brief 剪贴板历史插件。

    三个角色：

      · IBackgroundService：监听 QClipboard::dataChanged，写入历史；
      · IPageProvider：贡献"剪贴板"页面（搜索 / 置顶 / 删除 / 复制回剪贴板）；
      · ClipboardPageHost：页面与插件之间的窄接口，避免页面直接依赖插件类。

    平台提示：Wayland 下应用失焦时通常读不到系统剪贴板，记录会不全。
    插件不伪造支持，只在日志与页面空态中提示；真正的开关留给用户。
*/
class ClipboardPlugin : public QObject,
                        public litetools::plugin::PluginBase,
                        public litetools::plugin::IPageProvider,
                        public litetools::plugin::IBackgroundService,
                        public ClipboardPageHost
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/1.0" FILE "metadata.json")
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
    QList<ClipboardEntry> entries(const QString& search) const override;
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

protected:
    bool onInitialize(QString* errorMessage) override;
    void onActivate() override;
    void onDeactivate() override;
    void onShutdown() override;

private:
    void onClipboardChanged();
    void notifyPageChanged();
    void persistSetting(const QString& key, const QVariant& value);

    std::unique_ptr<ClipboardRepository> m_repository;
    QPointer<ClipboardPage> m_page;

    bool m_monitoring = false;
    bool m_monitoringEnabled = true;
    bool m_ignoreDuplicates = true;
    int m_maxItems = 500;

    //! 由插件写剪贴板时置位，避免把自己的写入又记一条
    bool m_suppressCapture = false;
    QString m_lastHash;
    QMetaObject::Connection m_clipboardConnection;
};

#endif // LITETOOLS_CLIPBOARD_PLUGIN_H
