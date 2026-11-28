#include "main_window.h"

#include "nav/side_nav.h"
#include "page_ids.h"
#include "pages/plugin_management_page.h"
#include "plugin/page_registry.h"
#include "theme/theme_manager.h"
#include "widgets/toast.h"
#include "window/resize_grip.h"
#include "window/title_bar.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QResizeEvent>
#include <QStackedWidget>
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

} // namespace

MainWindow::MainWindow(PageRegistry* pages,
                       PluginManager* plugins,
                       ThemeManager* theme,
                       QWidget* parent)
    : QMainWindow(parent)
    , m_pages(pages)
    , m_plugins(plugins)
    , m_theme(theme)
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
}

MainWindow::~MainWindow() = default;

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

void MainWindow::rebuildNavigation()
{
    if (m_nav == nullptr) {
        return;
    }

    // 插件被禁用/卸载后，其页面已从 PageRegistry 注销：
    // 这里销毁已创建的控件，避免页面继续持有失效的插件对象。
    const QStringList createdPageIds = m_createdPages.keys();
    for (const QString& id : createdPageIds) {
        if (id == QLatin1String(kPluginManagementPageId)) {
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

    const bool isHostPage = (m_currentPageId == QLatin1String(kPluginManagementPageId));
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

    // 宿主内置页：插件管理
    if (page == nullptr && pageId == QLatin1String(kPluginManagementPageId)) {
        auto* management = new PluginManagementPage(m_plugins, m_theme, m_stack);
        connect(management, &PluginManagementPage::notifyRequested, this,
                [this](const QString& title, const QString& message, int level) {
                    showToast(title, message, level);
                });
        page = management;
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
        updateWindowState();
    }
    QMainWindow::changeEvent(event);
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
