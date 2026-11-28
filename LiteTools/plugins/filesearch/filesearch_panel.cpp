#include "filesearch_panel.h"

#include "filesearch_engine.h"
#include "filesearch_format.h"
#include "filesearch_host.h"
#include "filesearch_model.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QProcess>
#include <QScreen>
#include <QSignalBlocker>
#include <QTableView>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace {

constexpr int kPanelWidth = 540;
constexpr int kPanelHeight = 420;
constexpr int kPanelResultLimit = 300;

#ifdef Q_OS_WIN
//! 后台进程弹窗时，SetForegroundWindow 可能被前台锁拒绝：临时挂到前台线程再激活
void forceForeground(QWidget* widget)
{
    if (widget == nullptr) {
        return;
    }

    HWND window = reinterpret_cast<HWND>(widget->winId());
    HWND foreground = ::GetForegroundWindow();
    if (foreground == window) {
        return;
    }

    const DWORD foregroundThread =
        (foreground != nullptr) ? ::GetWindowThreadProcessId(foreground, nullptr) : 0;
    const DWORD currentThread = ::GetCurrentThreadId();

    if (foregroundThread != 0 && foregroundThread != currentThread) {
        ::AttachThreadInput(foregroundThread, currentThread, TRUE);
        ::SetForegroundWindow(window);
        ::SetFocus(window);
        ::AttachThreadInput(foregroundThread, currentThread, FALSE);
    } else {
        ::SetForegroundWindow(window);
    }
}
#endif

} // namespace

FileSearchPanel::FileSearchPanel(FileSearchHost* host, QWidget* parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
    , m_host(host)
{
    buildUi();
}

FileSearchPanel::~FileSearchPanel()
{
    if (m_engine != nullptr) {
        m_engine->cancelAndWait();
    }
}

void FileSearchPanel::buildUi()
{
    setObjectName(QStringLiteral("fileSearchPanel"));
    setFixedSize(kPanelWidth, kPanelHeight);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 6, 10, 8);
    layout->setSpacing(6);

    m_dragBar = new QLabel(QStringLiteral("文件搜索"), this);
    m_dragBar->setObjectName(QStringLiteral("panelDragBar"));
    m_dragBar->setCursor(Qt::SizeAllCursor);
    m_dragBar->setToolTip(QStringLiteral("按住可拖动面板"));
    m_dragBar->installEventFilter(this);
    layout->addWidget(m_dragBar);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(QStringLiteral("fileSearchPanelSearch"));
    m_searchEdit->setPlaceholderText(QStringLiteral("输入文件名关键字，Enter 打开…"));
    m_searchEdit->setClearButtonEnabled(true);
    layout->addWidget(m_searchEdit);

    m_model = new FileSearchResultModel(this);

    m_view = new QTableView(this);
    m_view->setObjectName(QStringLiteral("fileSearchPanelResults"));
    m_view->setModel(m_model);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setShowGrid(false);
    m_view->setWordWrap(false);
    m_view->setTextElideMode(Qt::ElideMiddle);
    m_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_view->verticalHeader()->setVisible(false);
    m_view->verticalHeader()->setDefaultSectionSize(24);
    // 面板里只保留「名称」和「所在位置」，其余列隐藏以换取更多可见行
    m_view->setColumnHidden(FileSearchResultModel::TypeColumn, true);
    m_view->setColumnHidden(FileSearchResultModel::SizeColumn, true);
    m_view->setColumnHidden(FileSearchResultModel::ModifiedColumn, true);

    QHeaderView* header = m_view->horizontalHeader();
    header->setHighlightSections(false);
    header->setStretchLastSection(true);
    header->setSectionResizeMode(FileSearchResultModel::NameColumn,
                                 QHeaderView::Interactive);
    header->setSectionResizeMode(FileSearchResultModel::PathColumn,
                                 QHeaderView::Stretch);
    header->resizeSection(FileSearchResultModel::NameColumn, 220);

    layout->addWidget(m_view, 1);

    m_emptyLabel = new QLabel(this);
    m_emptyLabel->setObjectName(QStringLiteral("emptyState"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);
    layout->addWidget(m_emptyLabel, 1);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName(QStringLiteral("fileSearchPanelHint"));
    m_statusLabel->setWordWrap(true);
    layout->addWidget(m_statusLabel);

    m_engine = new FileSearchEngine(this);

    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(250);

    connect(m_debounce, &QTimer::timeout, this, &FileSearchPanel::startSearch);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() {
        m_debounce->start();
    });
    connect(m_view, &QTableView::doubleClicked, this, [this](const QModelIndex&) {
        openCurrent();
    });

    connect(m_engine, &FileSearchEngine::batchReady,
            this, &FileSearchPanel::onBatchReady);
    connect(m_engine, &FileSearchEngine::progressChanged,
            this, &FileSearchPanel::onProgressChanged);
    connect(m_engine, &FileSearchEngine::searchFinished,
            this, &FileSearchPanel::onSearchFinished);

    m_searchEdit->installEventFilter(this);
    m_view->installEventFilter(this);

    updateEmptyState();
    updateStatus();
}

void FileSearchPanel::popupAt(const QPoint& globalPosition)
{
    {
        // 每次唤起都是新的一次检索：清空关键字但不触发重复刷新
        const QSignalBlocker blocker(m_searchEdit);
        m_searchEdit->clear();
    }

    m_model->clearResults();
    updateEmptyState();

    QRect available;
    if (QScreen* screen = QGuiApplication::screenAt(globalPosition)) {
        available = screen->availableGeometry();
    } else if (QScreen* primary = QGuiApplication::primaryScreen()) {
        available = primary->availableGeometry();
    }

    int x = globalPosition.x() + 8;
    int y = globalPosition.y() + 12;

    if (available.isValid()) {
        const int maxX = available.x() + available.width() - width();
        const int maxY = available.y() + available.height() - height();
        if (x > maxX) {
            x = maxX;
        }
        if (x < available.x()) {
            x = available.x();
        }
        if (y > maxY) {
            // 光标下方放不下时翻到上方，避免面板被屏幕裁掉
            y = globalPosition.y() - height() - 12;
        }
        if (y < available.y()) {
            y = available.y();
        }
    }

    move(x, y);
    show();
    raise();

#ifdef Q_OS_WIN
    forceForeground(this);
#endif

    activateWindow();
    m_searchEdit->setFocus();

    // 首次唤起直接列出范围内前若干项，用户可以直接用方向键挑选
    startSearch();
}

void FileSearchPanel::startSearch()
{
    if (m_shutDown || m_host == nullptr) {
        return;
    }

    // 与页面共用同一份设置：范围、排除项、隐藏项都立即生效
    const FileSearchPreferences prefs = m_host->preferences();
    const QStringList roots = filesearch::existingDirectories(prefs.roots);
    if (roots.isEmpty()) {
        m_statusLabel->setText(
            QStringLiteral("尚未设置搜索范围：请先在「文件搜索」页选择文件夹。"));
        return;
    }

    FileSearchQuery query;
    query.rootPaths = roots;
    query.keyword = m_searchEdit->text().trimmed();
    query.matchCase = prefs.matchCase;
    query.includeHidden = prefs.includeHidden;
    query.maxResults = kPanelResultLimit;
    query.excludePatterns = prefs.excludes;

    m_model->clearResults();
    updateEmptyState();

    QString error;
    const quint64 id = m_engine->start(query, &error);
    if (id == 0) {
        m_activeId = 0;
        m_running = false;
        m_statusLabel->setText(QStringLiteral("搜索失败：%1").arg(error));
        updateEmptyState();
        return;
    }

    m_activeId = id;
    m_running = true;
    m_statusLabel->setText(QStringLiteral("正在扫描…"));
}

void FileSearchPanel::onBatchReady(quint64 searchId, const QList<FileSearchHit>& hits)
{
    if (m_shutDown || searchId != m_activeId) {
        return;
    }

    m_model->appendHits(hits);
    if (m_model->rowCount() > 0 && !m_view->currentIndex().isValid()) {
        m_view->setCurrentIndex(m_model->index(0, FileSearchResultModel::NameColumn));
    }
    updateEmptyState();
}

void FileSearchPanel::onProgressChanged(quint64 searchId,
                                        int scanned,
                                        int matched,
                                        qint64 elapsedMs)
{
    if (m_shutDown || searchId != m_activeId || !m_running) {
        return;
    }

    Q_UNUSED(elapsedMs)
    m_statusLabel->setText(
        QStringLiteral("↑↓ 选择 · Enter 打开 · Ctrl+Enter 定位 · 扫描 %1 项 · 命中 %2 项")
            .arg(filesearch_format::countText(scanned),
                 filesearch_format::countText(matched)));
}

void FileSearchPanel::onSearchFinished(quint64 searchId,
                                       bool canceled,
                                       bool truncated,
                                       int scanned,
                                       int matched,
                                       qint64 elapsedMs)
{
    if (m_shutDown || searchId != m_activeId) {
        return;
    }

    m_running = false;
    m_activeId = 0;
    updateEmptyState();

    if (m_model->rowCount() == 0) {
        m_statusLabel->setText(canceled ? QStringLiteral("已停止：没有匹配项。")
                                        : QStringLiteral("没有匹配项。"));
        return;
    }

    QString summary = QStringLiteral("↑↓ 选择 · Enter 打开 · Ctrl+Enter 定位 · 命中 %1 项 · %2 秒")
                          .arg(filesearch_format::countText(matched),
                               QString::number(elapsedMs / 1000.0, 'f', 1));
    if (truncated) {
        summary.prepend(QStringLiteral("已达上限："));
    }
    m_statusLabel->setText(summary);
}

void FileSearchPanel::updateStatus()
{
    m_statusLabel->setText(
        QStringLiteral("↑↓ 选择 · Enter 打开 · Ctrl+Enter 定位所在文件夹 · Esc 关闭"));
}

void FileSearchPanel::updateEmptyState()
{
    const bool hasRows = (m_model->rowCount() > 0);
    m_view->setVisible(hasRows);
    m_emptyLabel->setVisible(!hasRows);

    if (hasRows) {
        return;
    }

    if (m_running) {
        m_emptyLabel->setText(QStringLiteral("正在扫描…"));
    } else if (m_searchEdit->text().trimmed().isEmpty()) {
        m_emptyLabel->setText(QStringLiteral("输入关键字开始搜索。"));
    } else {
        m_emptyLabel->setText(QStringLiteral("没有匹配项。"));
    }
}

bool FileSearchPanel::eventFilter(QObject* watched, QEvent* event)
{
    // 拖动标题条：无边框弹窗没有系统标题栏，只能自己处理位移
    if (watched == m_dragBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                m_dragging = true;
                m_dragOffset = mouse->globalPos() - frameGeometry().topLeft();
                return true;
            }
        } else if (event->type() == QEvent::MouseMove && m_dragging) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            move(mouse->globalPos() - m_dragOffset);
            return true;
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_dragging = false;
            return true;
        }
    }

    if (event->type() != QEvent::KeyPress) {
        return QWidget::eventFilter(watched, event);
    }

    auto* key = static_cast<QKeyEvent*>(event);
    switch (key->key()) {
    case Qt::Key_Escape:
        hide();
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (key->modifiers() & Qt::ControlModifier) {
            revealCurrent();
        } else {
            openCurrent();
        }
        return true;
    case Qt::Key_Up:
    case Qt::Key_Down:
        if (watched == m_searchEdit) {
            moveSelection(key->key() == Qt::Key_Down ? 1 : -1);
            return true;
        }
        break;
    default:
        break;
    }

    return QWidget::eventFilter(watched, event);
}

const FileSearchHit* FileSearchPanel::currentHit() const
{
    const QModelIndex index = m_view->currentIndex();
    if (!index.isValid()) {
        return nullptr;
    }
    return m_model->hitAt(index.row());
}

void FileSearchPanel::openCurrent()
{
    const FileSearchHit* hit = currentHit();
    if (hit == nullptr) {
        return;
    }

    const QString path = hit->path;
    hide();
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void FileSearchPanel::revealCurrent()
{
    const FileSearchHit* hit = currentHit();
    if (hit == nullptr) {
        return;
    }

    const QString path = hit->path;
    hide();

#if defined(Q_OS_WIN)
    const QString argument = QStringLiteral("/select,") + QDir::toNativeSeparators(path);
    if (!QProcess::startDetached(QStringLiteral("explorer.exe"), { argument })) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
    }
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
}

void FileSearchPanel::moveSelection(int delta)
{
    const int rows = m_model->rowCount();
    if (rows == 0) {
        return;
    }

    const QModelIndex current = m_view->currentIndex();
    int row = current.isValid() ? current.row() : -1;
    row = qBound(0, row + delta, rows - 1);

    const QModelIndex target = m_model->index(row, FileSearchResultModel::NameColumn);
    m_view->setCurrentIndex(target);
    m_view->scrollTo(target);
}

void FileSearchPanel::shutdown()
{
    m_shutDown = true;

    if (m_debounce != nullptr) {
        m_debounce->stop();
    }
    if (m_engine != nullptr) {
        m_engine->cancelAndWait();
    }

    m_host = nullptr;
    m_searchEdit->setEnabled(false);
    m_statusLabel->setText(QStringLiteral("插件已停用。"));
}
