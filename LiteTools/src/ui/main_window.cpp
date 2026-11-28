#include "main_window.h"

#include "config/settings_store.h"
#include "nav/side_nav.h"
#include "page_ids.h"
#include "pages/plugin_management_page.h"
#include "pages/settings_page.h"
#include "plugin/page_registry.h"
#include "theme/theme_manager.h"
#include "tray/system_tray.h"
#include "widgets/toast.h"
#include "window/resize_grip.h"
#include "window/title_bar.h"

#include <QCloseEvent>
#include <QDebug>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QResizeEvent>
#include <QScreen>
#include <QShowEvent>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace litetools {
namespace {

constexpr int kResizeBorder = 5;
constexpr int kResizeCorner = 10;

const QString kGeometryKey = QStringLiteral("window/geometry");
const QString kMaximizedKey = QStringLiteral("window/maximized");

//! 宿主内置页面（不来自插件，也不会随插件启停被移除）
bool isHostPageId(const QString& pageId)
{
    return pageId == QLatin1String(kPluginManagementPageId)
           || pageId == QLatin1String(kSettingsPageId);
}

} // namespace

MainWindow::MainWindow(PageRegistry* pages,
                       PluginManager* plugins,
                       ThemeManager* theme,
                       SettingsStore* settings,
                       const AppPaths* paths,
                       QWidget* parent)
    : QMainWindow(parent)
    , m_pages(pages)
    , m_plugins(plugins)
    , m_theme(theme)
    , m_settings(settings)
    , m_paths(paths)
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setWindowTitle(QStringLiteral("LiteTools"));
    setMinimumSize(960, 640);
    resize(1120, 720);

    const QIcon icon(QStringLiteral(":/icons/app.svg"));
    if (!icon.isNull()) {
        setWindowIcon(icon);
    }

    buildUi();

    if (m_pages != nullptr) {
        connect(m_pages, &PageRegistry::pagesChanged,
                this, &MainWindow::rebuildNavigation);
    }

    rebuildNavigation();
    createResizeGrips();
    updateWindowState();

    restoreWindowState();

    m_trayHintShown = (m_settings != nullptr)
                      && m_settings->value(QStringLiteral("ui/trayHintShown"), false).toBool();
    createTray();
}

MainWindow::~MainWindow()
{
    saveWindowState();
}

void MainWindow::restoreWindowState()
{
    if (m_settings == nullptr) {
        return;
    }

    const QString encoded = m_settings->value(kGeometryKey).toString();
    if (!encoded.isEmpty()) {
        const QStringList parts = encoded.split(QLatin1Char(','));
        if (parts.size() == 4) {
            bool okX = false;
            bool okY = false;
            bool okWidth = false;
            bool okHeight = false;
            const int x = parts.at(0).toInt(&okX);
            const int y = parts.at(1).toInt(&okY);
            const int width = parts.at(2).toInt(&okWidth);
            const int height = parts.at(3).toInt(&okHeight);

            if (okX && okY && okWidth && okHeight && width > 0 && height > 0) {
                setGeometry(sanitizedGeometry(QRect(x, y, width, height)));
            }
        }
    }

    // 最大化推迟到 showEvent：构造期就把窗口弹出来会抢在插件初始化之前
    m_pendingMaximize = m_settings->value(kMaximizedKey, false).toBool();
}

void MainWindow::saveWindowState()
{
    if (m_settings == nullptr) {
        return;
    }

    // 最小化/隐藏时 geometry 不可靠，保留上一次记录
    if (isMinimized()) {
        return;
    }

    const bool maximized = isMaximized();
    // 最大化时 geometry() 是屏幕大小，normalGeometry() 才是"还原后"的尺寸
    const QRect rect = maximized ? normalGeometry() : geometry();
    if (!rect.isValid() || rect.width() <= 0 || rect.height() <= 0) {
        return;
    }

    m_settings->setValue(kGeometryKey,
                         QStringLiteral("%1,%2,%3,%4")
                             .arg(rect.x())
                             .arg(rect.y())
                             .arg(rect.width())
                             .arg(rect.height()));
    m_settings->setValue(kMaximizedKey, maximized);
}

QRect MainWindow::sanitizedGeometry(const QRect& stored) const
{
    QRect rect = stored;
    rect.setWidth(qMax(rect.width(), minimumWidth()));
    rect.setHeight(qMax(rect.height(), minimumHeight()));

    // 只要与任意一块屏幕有交集就认为可用（换显示器后可能只露出一部分）
    const QList<QScreen*> screens = QGuiApplication::screens();
    for (QScreen* screen : screens) {
        if (screen != nullptr && screen->availableGeometry().intersects(rect)) {
            return rect;
        }
    }

    // 完全不在任何屏幕上：放到主屏中央，尺寸收敛到可用区域
    QScreen* primary = QGuiApplication::primaryScreen();
    if (primary == nullptr) {
        return rect;
    }

    const QRect available = primary->availableGeometry();
    const int width = qMin(rect.width(), available.width());
    const int height = qMin(rect.height(), available.height());
    return QRect(available.center() - QPoint(width / 2, height / 2), QSize(width, height));
}

void MainWindow::buildUi()
{
    m_root = new QWidget(this);
    m_root->setObjectName(QStringLiteral("mainRoot"));

    auto* rootLayout = new QVBoxLayout(m_root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_titleBar = new TitleBar(m_theme, m_root);
    rootLayout->addWidget(m_titleBar);

    auto* body = new QWidget(m_root);
    auto* bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    m_nav = new SideNav(m_pages, m_theme, body);
    m_stack = new QStackedWidget(body);
    m_welcomePage = createPlaceholderPage(
        QStringLiteral("从左侧选择一个工具页面开始\n插件页面会在加载后出现在导航中"));
    m_stack->addWidget(m_welcomePage);

    bodyLayout->addWidget(m_nav);
    bodyLayout->addWidget(m_stack, 1);

    rootLayout->addWidget(body, 1);
    setCentralWidget(m_root);

    connect(m_titleBar, &TitleBar::minimizeRequested, this, &QWidget::showMinimized);
    connect(m_titleBar, &TitleBar::maximizeRestoreRequested, this, [this]() {
        if (isMaximized()) {
            showNormal();
        } else {
            showMaximized();
        }
    });
    connect(m_titleBar, &TitleBar::closeRequested, this, &QWidget::close);
    connect(m_nav, &SideNav::pageActivated, this, &MainWindow::activatePage);
}

void MainWindow::createTray()
{
    m_tray = new SystemTray(m_settings, this);

    if (!m_tray->isAvailable()) {
        // 没有托盘宿主时保持原有语义：关闭窗口 = 退出程序。
        // 绝不能只隐藏窗口，否则用户没有任何入口把程序叫回来。
        qWarning().noquote()
            << QStringLiteral("[LiteTools] 当前桌面没有可用的系统托盘，"
                              "关闭窗口将直接退出。");
        return;
    }

    connect(m_tray, &SystemTray::showWindowRequested, this, &MainWindow::showFromTray);
    connect(m_tray, &SystemTray::quitRequested, this, &MainWindow::quitRequested);
    m_tray->show();
}

bool MainWindow::hasSystemTray() const
{
    return (m_tray != nullptr) && m_tray->isAvailable();
}

void MainWindow::hideToTray(const QString& hint)
{
    if (m_tray == nullptr || !m_tray->isAvailable()) {
        return;
    }

    // 藏起来之前先落盘；最大化状态由 updateWindowState 持续跟踪
    saveWindowState();

    hide();

    // 只提示一次：告诉用户"窗口还在后台"，避免以为程序已经被关掉。
    if (!m_trayHintShown) {
        m_trayHintShown = true;
        if (m_settings != nullptr) {
            m_settings->setValue(QStringLiteral("ui/trayHintShown"), true);
        }
        m_tray->showBalloon(QStringLiteral("LiteTools"), hint);
    }
}

void MainWindow::showFromTray()
{
    if (isMinimized()) {
        setWindowState(windowState() & ~Qt::WindowMinimized);
    }

    if (m_restoreMaximized) {
        showMaximized();
    } else {
        showNormal();
    }

    raise();
    activateWindow();

#ifdef Q_OS_WIN
    // 进程在后台时 SetForegroundWindow 会被前台锁拒绝（快捷键唤起的典型场景）。
    // 临时挂到当前前台线程上再激活，成功后立即解挂。
    HWND window = reinterpret_cast<HWND>(winId());
    HWND foreground = ::GetForegroundWindow();
    if (foreground != nullptr && foreground != window) {
        const DWORD foregroundThread = ::GetWindowThreadProcessId(foreground, nullptr);
        const DWORD currentThread = ::GetCurrentThreadId();
        if (foregroundThread != 0 && foregroundThread != currentThread) {
            ::AttachThreadInput(foregroundThread, currentThread, TRUE);
            ::SetForegroundWindow(window);
            ::SetFocus(window);
            ::AttachThreadInput(foregroundThread, currentThread, FALSE);
        }
    }
#endif
}

void MainWindow::rebuildNavigation()
{
    if (m_nav == nullptr) {
        return;
    }

    // 插件被禁用/卸载后，其页面已从 PageRegistry 注销：
    // 这里销毁已创建的控件，避免页面继续持有失效的插件对象。
    const QStringList createdPageIds = m_createdPages.keys();
    for (const QString& id : createdPageIds) {
        if (isHostPageId(id)) {
            continue;
        }
        if (m_pages != nullptr && m_pages->page(id) != nullptr) {
            continue;
        }

        QWidget* page = m_createdPages.take(id);
        if (page == nullptr) {
            continue;
        }
        if (m_stack->currentWidget() == page) {
            m_currentPageId.clear();
            m_stack->setCurrentWidget(m_welcomePage);
        }
        m_stack->removeWidget(page);
        page->deleteLater();
    }

    m_nav->rebuild();

    if (m_currentPageId.isEmpty()) {
        return;
    }

    const bool isHostPage = isHostPageId(m_currentPageId);
    const bool stillExists = isHostPage
                             || ((m_pages != nullptr)
                                 && (m_pages->page(m_currentPageId) != nullptr));
    if (!stillExists) {
        m_currentPageId.clear();
        m_nav->setCurrentPage(QString());
        if (m_stack != nullptr) {
            m_stack->setCurrentWidget(m_welcomePage);
        }
    } else {
        m_nav->setCurrentPage(m_currentPageId);
    }
}

void MainWindow::activatePage(const QString& pageId)
{
    if (pageId.isEmpty() || m_stack == nullptr) {
        return;
    }

    QWidget* page = m_createdPages.value(pageId, nullptr);

    // 宿主内置页：插件管理 / 设置
    if (page == nullptr && pageId == QLatin1String(kPluginManagementPageId)) {
        auto* management = new PluginManagementPage(m_plugins, m_theme, m_stack);
        connect(management, &PluginManagementPage::notifyRequested, this,
                [this](const QString& title, const QString& message, int level) {
                    showToast(title, message, level);
                });
        page = management;
    }

    if (page == nullptr && pageId == QLatin1String(kSettingsPageId)) {
        auto* settings = new SettingsPage(m_settings, m_theme, m_plugins, m_paths, m_stack);
        connect(settings, &SettingsPage::notifyRequested, this,
                [this](const QString& title, const QString& message, int level) {
                    showToast(title, message, level);
                });
        page = settings;
    }

    if (page == nullptr) {
        page = (m_pages != nullptr) ? m_pages->createPage(pageId, m_stack) : nullptr;
    }

    if (page == nullptr) {
        page = createPlaceholderPage(QStringLiteral("页面创建失败：%1").arg(pageId));
    }

    if (!m_createdPages.contains(pageId)) {
        m_stack->addWidget(page);
        m_createdPages.insert(pageId, page);
    }

    m_stack->setCurrentWidget(page);
    m_currentPageId = pageId;
    m_nav->setCurrentPage(pageId);
}

void MainWindow::showToast(const QString& title, const QString& message, int level)
{
    if (m_toast == nullptr) {
        m_toast = new Toast(m_root, m_theme);
    }
    m_toast->showMessage(title, message, level);
}

QWidget* MainWindow::createPlaceholderPage(const QString& text)
{
    auto* label = new QLabel(text, m_stack != nullptr ? static_cast<QWidget*>(m_stack)
                                                      : static_cast<QWidget*>(this));
    label->setObjectName(QStringLiteral("pagePlaceholder"));
    label->setAlignment(Qt::AlignCenter);
    label->setWordWrap(true);
    label->setContentsMargins(24, 24, 24, 24);
    return label;
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::WindowStateChange) {
        if (isMinimized() && m_tray != nullptr && m_tray->isAvailable()
            && m_tray->minimizeToTray()) {
            // 等这次状态切换彻底结束再隐藏：在事件处理中直接 hide()
            // 会让部分窗口管理器把窗口重新显示出来。
            QTimer::singleShot(0, this, [this]() {
                if (isVisible() && isMinimized()) {
                    hideToTray(QStringLiteral("程序已最小化到托盘，"
                                              "左键单击托盘图标可恢复窗口。"));
                }
            });
        }
        updateWindowState();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    const bool trayReady = (m_tray != nullptr) && m_tray->isAvailable();

    if (trayReady && m_tray->closeToTray()) {
        // 关闭只隐藏：剪贴板监听等后台服务必须继续运行。
        event->ignore();
        hideToTray(QStringLiteral("程序仍在后台运行，左键单击托盘图标可恢复窗口。"));
        return;
    }

    saveWindowState();
    QMainWindow::closeEvent(event);

    if (trayReady) {
        // 有托盘时装配层会关闭 quitOnLastWindowClosed，这里显式退出，
        // 保证用户取消勾选"关闭窗口时隐藏到托盘"后仍是"关闭即退出"。
        emit quitRequested();
    }
}

void MainWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);

    if (m_pendingMaximize) {
        // 只恢复一次：之后用户手动还原窗口不应被再次最大化
        m_pendingMaximize = false;
        showMaximized();
    }
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    layoutResizeGrips();
}

void MainWindow::updateWindowState()
{
    if (m_titleBar != nullptr) {
        m_titleBar->setMaximized(isMaximized());
    }

    // 记录"最近一次非最小化时的最大化状态"：
    // 最小化时 isMaximized() 会变成 false，直接读会把最大化窗口恢复成普通窗口。
    if (!isMinimized()) {
        m_restoreMaximized = isMaximized();
    }

    const bool gripsVisible = !isMaximized();
    for (ResizeGrip* grip : m_grips) {
        grip->setVisible(gripsVisible);
    }
    layoutResizeGrips();
}

void MainWindow::createResizeGrips()
{
    // 统一用子控件热区处理缩放：不依赖平台的原生命中测试，
    // Windows 上也不会因为无边框窗口缺少 WS_THICKFRAME 而失效。
    const QList<Qt::Edges> edgeList = {
        Qt::TopEdge | Qt::LeftEdge,
        Qt::TopEdge,
        Qt::TopEdge | Qt::RightEdge,
        Qt::RightEdge,
        Qt::BottomEdge | Qt::RightEdge,
        Qt::BottomEdge,
        Qt::BottomEdge | Qt::LeftEdge,
        Qt::LeftEdge,
    };

    for (Qt::Edges edges : edgeList) {
        auto* grip = new ResizeGrip(edges, this);
        grip->resize(0, 0);
        m_grips.append(grip);
    }
    layoutResizeGrips();
}

void MainWindow::layoutResizeGrips()
{
    if (m_grips.isEmpty()) {
        return;
    }

    const int width = this->width();
    const int height = this->height();

    for (ResizeGrip* grip : m_grips) {
        // 按创建顺序：四角 + 四边（与 createResizeGrips 的列表一一对应）
        const int index = m_grips.indexOf(grip);
        switch (index) {
        case 0:
            grip->setGeometry(0, 0, kResizeCorner, kResizeCorner);
            break;
        case 1:
            grip->setGeometry(kResizeCorner, 0, width - 2 * kResizeCorner, kResizeBorder);
            break;
        case 2:
            grip->setGeometry(width - kResizeCorner, 0, kResizeCorner, kResizeCorner);
            break;
        case 3:
            grip->setGeometry(width - kResizeBorder, kResizeCorner,
                              kResizeBorder, height - 2 * kResizeCorner);
            break;
        case 4:
            grip->setGeometry(width - kResizeCorner, height - kResizeCorner,
                              kResizeCorner, kResizeCorner);
            break;
        case 5:
            grip->setGeometry(kResizeCorner, height - kResizeBorder,
                              width - 2 * kResizeCorner, kResizeBorder);
            break;
        case 6:
            grip->setGeometry(0, height - kResizeCorner, kResizeCorner, kResizeCorner);
            break;
        case 7:
            grip->setGeometry(0, kResizeCorner, kResizeBorder, height - 2 * kResizeCorner);
            break;
        default:
            break;
        }
        grip->raise();
    }
}

#ifdef Q_OS_WIN
bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, long* result)
{
    Q_UNUSED(eventType)

    MSG* msg = static_cast<MSG*>(message);
    HWND hwnd = msg->hwnd;

    // 注意：这里不能用 winId()。窗口创建期间（WM_NCCREATE 之后）仍会派发消息，
    // 此时 QWidget::winId() 会重入创建流程，使 CreateWindowEx 失败且 GetLastError 为 0。
    // 消息自带的 hwnd 才是当前正在处理的窗口句柄。
    if (hwnd == nullptr) {
        return QMainWindow::nativeEvent(eventType, message, result);
    }

    if (msg->message == WM_GETMINMAXINFO) {
        // 无边框窗口默认最大化会覆盖任务栏，这里把最大化区域限制到工作区
        HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info;
        info.cbSize = sizeof(MONITORINFO);
        if (GetMonitorInfo(monitor, &info)) {
            auto* minMaxInfo = reinterpret_cast<MINMAXINFO*>(msg->lParam);
            minMaxInfo->ptMaxPosition.x = info.rcWork.left - info.rcMonitor.left;
            minMaxInfo->ptMaxPosition.y = info.rcWork.top - info.rcMonitor.top;
            minMaxInfo->ptMaxSize.x = info.rcWork.right - info.rcWork.left;
            minMaxInfo->ptMaxSize.y = info.rcWork.bottom - info.rcWork.top;
            *result = 0;
            return true;
        }
    }

    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif

} // namespace litetools
