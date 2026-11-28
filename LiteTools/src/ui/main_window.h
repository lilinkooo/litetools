#ifndef LITETOOLS_UI_MAIN_WINDOW_H
#define LITETOOLS_UI_MAIN_WINDOW_H

#include <QHash>
#include <QList>
#include <QMainWindow>
#include <QString>

class QCloseEvent;
class QEvent;
class QStackedWidget;

namespace litetools {

class AppPaths;
class PageRegistry;
class PluginManager;
class ResizeGrip;
class SettingsStore;
class SideNav;
class SystemTray;
class ThemeManager;
class TitleBar;
class Toast;

/*!
    \brief 主窗口：无边框 + 自绘标题栏 + 侧边导航 + 懒加载页面容器。

    页面来源是 PageRegistry：
      · 构建时先显示欢迎页；
      · 插件注册页面后（pagesChanged），导航自动重建；
      · 首次点击某个页面时才调用 createPage() 创建控件（懒加载）。

    窗口行为：
      · Windows：WM_NCHITTEST 处理边缘缩放、WM_GETMINMAXINFO 修正最大化区域
        （避免无边框窗口盖住任务栏），标题栏拖动走系统非客户区；
      · 其它平台：标题栏手工拖动 + 8 个边缘热区缩放（Qt 5.14 没有 startSystemMove）。

    托盘行为（步骤 14）：
      · 托盘可用时，关闭/最小化都可以只把窗口藏起来，程序继续在后台运行
        （剪贴板监听等后台服务依赖这一点）；
      · 是否隐藏由托盘菜单里的两个开关控制，并持久化到设置；
      · 托盘不可用时一律沿用"关闭即退出"，避免窗口藏起来没有入口恢复。

    窗口几何（步骤 25）：
      · 关闭、隐藏到托盘、退出时记录 `window/geometry` 与 `window/maximized`；
      · 启动时恢复，但会先校验矩形是否落在现有屏幕上（换显示器/拔掉副屏后
        不会把窗口恢复到看不见的地方）。

    \note 本类不负责退出流程：托盘"退出"只发出 quitRequested()，
          由装配层（main.cpp）决定如何结束事件循环。
*/
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(PageRegistry* pages,
               PluginManager* plugins,
               ThemeManager* theme,
               SettingsStore* settings,
               const AppPaths* paths,
               QWidget* parent = nullptr);
    ~MainWindow() override;

    //! 显示一条浮层提示；level 0=Info 1=Success 2=Warning 3=Error
    void showToast(const QString& title, const QString& message, int level);

    //! 当前桌面是否有可用的系统托盘
    bool hasSystemTray() const;

public slots:
    //! 从托盘/第二次启动的实例恢复窗口（清掉最小化状态并抢焦点）
    void showFromTray();

    //! 切换到某个页面（宿主页或插件页）；不存在时显示占位页
    void activatePage(const QString& pageId);

signals:
    //! 用户在托盘菜单里选择"退出"
    void quitRequested();

protected:
    void changeEvent(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray& eventType, void* message, long* result) override;
#endif

private:
    void buildUi();
    void createTray();
    void hideToTray(const QString& hint);
    void rebuildNavigation();
    void updateWindowState();
    void layoutResizeGrips();
    void createResizeGrips();
    QWidget* createPlaceholderPage(const QString& text);

    //! 恢复上次的窗口大小/位置与最大化状态
    void restoreWindowState();

    //! 记录当前窗口几何；最小化时跳过（几何值不可靠）
    void saveWindowState();

    //! 把保存的矩形约束到现有屏幕上（换显示器后不会跑到屏幕外）
    QRect sanitizedGeometry(const QRect& stored) const;

    PageRegistry* m_pages = nullptr;
    PluginManager* m_plugins = nullptr;
    ThemeManager* m_theme = nullptr;
    SettingsStore* m_settings = nullptr;
    const AppPaths* m_paths = nullptr;

    QWidget* m_root = nullptr;
    TitleBar* m_titleBar = nullptr;
    SideNav* m_nav = nullptr;
    QStackedWidget* m_stack = nullptr;
    QWidget* m_welcomePage = nullptr;
    Toast* m_toast = nullptr;
    SystemTray* m_tray = nullptr;

    QHash<QString, QWidget*> m_createdPages;
    QList<ResizeGrip*> m_grips;
    QString m_currentPageId;
    bool m_trayHintShown = false;

    //! 首次显示后要恢复为最大化（延后到 showEvent，避免构造期就把窗口弹出来）
    bool m_pendingMaximize = false;

    //! 隐藏到托盘前是否处于最大化，用于恢复时还原同样的状态
    bool m_restoreMaximized = false;
};

} // namespace litetools

#endif // LITETOOLS_UI_MAIN_WINDOW_H
