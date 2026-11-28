#ifndef LITETOOLS_UI_PLUGIN_MANAGEMENT_PAGE_H
#define LITETOOLS_UI_PLUGIN_MANAGEMENT_PAGE_H

#include <QWidget>

#include "plugin/plugin_manager.h"

class QLabel;
class QVBoxLayout;

namespace litetools {

class ThemeManager;

/*!
    \brief 宿主内置页面：插件管理。

    展示 PluginManager 的当前快照（名称/版本/状态/能力/错误），
    提供启用/禁用开关与"打开插件目录"。

    启停直接调用 `PluginManager::setPluginEnabled()`：它会持久化状态并全量
    重扫插件（重建页面、重算依赖），因此本页只需要在操作后 refresh()，
    导航与插件页由 PageRegistry::pagesChanged 自动更新。

    \note 失败原因通过 notifyRequested 交给主窗口以 Toast 呈现；
          不在此处弹 QMessageBox，避免打断操作流。
*/
class PluginManagementPage : public QWidget
{
    Q_OBJECT

public:
    PluginManagementPage(PluginManager* plugins,
                         ThemeManager* theme,
                         QWidget* parent = nullptr);

signals:
    void notifyRequested(const QString& title, const QString& message, int level);

private:
    void refresh();
    QWidget* createPluginCard(const PluginDescriptor& descriptor);
    void togglePlugin(const QString& pluginId, bool enabled);
    void openPluginDirectory();

    PluginManager* m_plugins = nullptr;
    ThemeManager* m_theme = nullptr;
    QVBoxLayout* m_listLayout = nullptr;
    QLabel* m_summaryLabel = nullptr;
};

} // namespace litetools

#endif // LITETOOLS_UI_PLUGIN_MANAGEMENT_PAGE_H
