#ifndef LITETOOLS_FILESEARCH_PLUGIN_H
#define LITETOOLS_FILESEARCH_PLUGIN_H

#include <QMetaObject>
#include <QObject>
#include <QPointer>
#include <QString>

#include "litetools/plugin/IPageProvider.h"
#include "litetools/plugin/PluginBase.h"
#include "litetools/plugin/plugin_sdk.h"

class FileSearchPage;

/*!
    \brief 文件搜索插件（阶段 1：只贡献页面，无面板与快捷键）。

    与剪贴板插件的差别：

      · 不监听系统事件，不需要后台常驻服务；
      · 重活（目录遍历）在页面自己的 FileSearchEngine 里，插件只负责生命周期；
      · 页面自包含，插件在 shutdown 时调用 page->shutdown() 终止检索。

    后续阶段（面板、快捷键、搜索范围持久化）会在这个类上继续扩展，
    但页面与引擎的边界保持不变。
*/
class FileSearchPlugin : public QObject,
                         public litetools::plugin::PluginBase,
                         public litetools::plugin::IPageProvider
{
    Q_OBJECT
    // IID 必须手写字面量：moc 不展开宏（见 plugin_version.h）
    Q_PLUGIN_METADATA(IID "com.litetools.plugin.IPlugin/2.0" FILE "metadata.json")
    Q_INTERFACES(litetools::plugin::IPlugin litetools::plugin::IPageProvider)

public:
    explicit FileSearchPlugin(QObject* parent = nullptr);

    litetools::plugin::PluginMetadata metadata() const override;

    QList<litetools::plugin::PageDescriptor> pages() const override;
    QWidget* createPage(const QString& pageId, QWidget* parent) override;

protected:
    bool onInitialize(QString* errorMessage) override;
    void onDeactivate() override;
    void onShutdown() override;

private:
    QPointer<FileSearchPage> m_page;
};

#endif // LITETOOLS_FILESEARCH_PLUGIN_H
