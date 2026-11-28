#ifndef LITETOOLS_UI_SETTINGS_PAGE_H
#define LITETOOLS_UI_SETTINGS_PAGE_H

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QVBoxLayout;

namespace litetools {

class AppPaths;
class PluginManager;
class SettingsStore;
class ThemeManager;

/*!
    \brief 宿主内置页面：设置。

    只放"主程序自己的"设置，不放任何插件设置：

      · 外观：主题模式（跟随系统 / 浅色 / 深色）；
      · 窗口与托盘：关闭/最小化时隐藏到托盘；
      · 插件：是否允许 Linux 上真正 dlclose（需要重启）；
      · 插件设置：聚合各插件通过 ISettingsPageProvider 提供的设置控件；
      · 目录：数据 / 日志 / 插件目录（只读展示 + 打开）；
      · 关于：版本与 Qt 版本；
      · 重置：清空主程序设置（不动插件数据）。

    约定：

      · 所有写操作都走 SettingsStore，键名与使用方保持一致
        （`appearance/theme`、`window/closeToTray`、`window/minimizeToTray`、
        `plugins/allowUnloadOnLinux`）；
      · 主题是例外：走 ThemeManager::setMode()，因为它同时要重刷 QSS 与 QPalette；
      · 结果通过 notifyRequested 交给主窗口以 Toast 呈现，不在页内弹提示框；
      · 插件设置控件在插件停用时**立即销毁**（此时插件还活着，控件析构安全），
        不能只 deleteLater——那会晚于 plugin->shutdown()，插件里的宿主指针已失效。
*/
class SettingsPage : public QWidget
{
    Q_OBJECT

public:
    SettingsPage(SettingsStore* settings,
                 ThemeManager* theme,
                 PluginManager* plugins,
                 const AppPaths* paths,
                 QWidget* parent = nullptr);

signals:
    void notifyRequested(const QString& title, const QString& message, int level);

private:
    QWidget* buildAppearanceSection();
    QWidget* buildTraySection();
    QWidget* buildPluginSection();
    QWidget* buildPluginSettingsSection();
    QWidget* buildPathsSection();
    QWidget* buildAboutSection();
    QWidget* buildResetSection();

    //! 重建"插件设置"分区（插件启停后调用）
    void rebuildPluginSettings();

    //! 一行「标签 + 可选中路径 + 打开按钮」
    QWidget* createPathRow(const QString& title, const QString& path, bool isDirectory);

    void applyThemeMode(int index);
    void resetSettings();

    SettingsStore* m_settings = nullptr;
    ThemeManager* m_theme = nullptr;
    PluginManager* m_plugins = nullptr;
    const AppPaths* m_paths = nullptr;

    QComboBox* m_themeCombo = nullptr;
    QCheckBox* m_closeToTrayCheck = nullptr;
    QCheckBox* m_minimizeToTrayCheck = nullptr;
    QCheckBox* m_allowUnloadCheck = nullptr;
    QVBoxLayout* m_pluginSettingsLayout = nullptr;
    QWidget* m_pluginSettingsEmpty = nullptr;
};

} // namespace litetools

#endif // LITETOOLS_UI_SETTINGS_PAGE_H
