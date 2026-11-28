#ifndef LITETOOLS_UI_MAIN_WINDOW_H
#define LITETOOLS_UI_MAIN_WINDOW_H

#include <QHash>
#include <QList>
#include <QMainWindow>
#include <QString>

class QStackedWidget;

namespace litetools {

class PageRegistry;
class PluginManager;
class ResizeGrip;
class SideNav;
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

    \note 这一步只做主框架；控件库与插件管理页在步骤 10。
*/
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(PageRegistry* pages,
               PluginManager* plugins,
               ThemeManager* theme,
               QWidget* parent = nullptr);
    ~MainWindow() override;

    //! 显示一条浮层提示；level 0=Info 1=Success 2=Warning 3=Error
    void showToast(const QString& title, const QString& message, int level);

protected:
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray& eventType, void* message, long* result) override;
#endif

private:
    void buildUi();
    void rebuildNavigation();
    void activatePage(const QString& pageId);
    void updateWindowState();
    void layoutResizeGrips();
    void createResizeGrips();
    QWidget* createPlaceholderPage(const QString& text);

    PageRegistry* m_pages = nullptr;
    PluginManager* m_plugins = nullptr;
    ThemeManager* m_theme = nullptr;

    QWidget* m_root = nullptr;
    TitleBar* m_titleBar = nullptr;
    SideNav* m_nav = nullptr;
    QStackedWidget* m_stack = nullptr;
    QWidget* m_welcomePage = nullptr;
    Toast* m_toast = nullptr;

    QHash<QString, QWidget*> m_createdPages;
    QList<ResizeGrip*> m_grips;
    QString m_currentPageId;
};

} // namespace litetools

#endif // LITETOOLS_UI_MAIN_WINDOW_H
