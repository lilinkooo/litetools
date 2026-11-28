#include "clipboard_panel.h"

#include "clipboard_page_host.h"
#include "clipboard_text.h"

#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMouseEvent>
#include <QScreen>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace {

constexpr int kPanelWidth = 400;
constexpr int kPanelHeight = 440;
constexpr int kEntryLimit = 200;

#ifdef Q_OS_WIN
//! 后台进程弹出面板时，SetForegroundWindow 可能被前台锁拒绝：临时挂到前台线程再激活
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

ClipboardPanel::ClipboardPanel(ClipboardPageHost* host, bool pasteSupported, QWidget* parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
    , m_host(host)
    , m_pasteSupported(pasteSupported)
{
    setObjectName(QStringLiteral("clipboardPanel"));
    setFixedSize(kPanelWidth, kPanelHeight);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 6, 10, 8);
    layout->setSpacing(6);

    m_dragBar = new QLabel(QStringLiteral("剪贴板"), this);
    m_dragBar->setObjectName(QStringLiteral("panelDragBar"));
    m_dragBar->setCursor(Qt::SizeAllCursor);
    m_dragBar->setToolTip(QStringLiteral("按住可拖动面板"));
    m_dragBar->installEventFilter(this);
    layout->addWidget(m_dragBar);

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setObjectName(QStringLiteral("clipboardPanelSearch"));
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索剪贴板历史…"));
    m_searchEdit->setClearButtonEnabled(true);
    layout->addWidget(m_searchEdit);

    m_list = new QListWidget(this);
    m_list->setObjectName(QStringLiteral("clipboardPanelList"));
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(m_list, 1);

    m_emptyLabel = new QLabel(QStringLiteral("还没有记录\n复制任意文本后按 Ctrl+Alt+V 试试"), this);
    m_emptyLabel->setObjectName(QStringLiteral("emptyState"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setWordWrap(true);
    layout->addWidget(m_emptyLabel, 1);

    m_hintLabel = new QLabel(this);
    m_hintLabel->setObjectName(QStringLiteral("clipboardPanelHint"));
    m_hintLabel->setWordWrap(true);
    layout->addWidget(m_hintLabel);
    updateHint();

    m_searchTimer = new QTimer(this);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(150);

    connect(m_searchTimer, &QTimer::timeout, this, &ClipboardPanel::refresh);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { m_searchTimer->start(); });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem*) {
        acceptCurrent(true);
    });

    m_searchEdit->installEventFilter(this);
    m_list->installEventFilter(this);

    refresh();
}

void ClipboardPanel::popupAt(const QPoint& globalPosition)
{
    {
        // 每次唤起都是新的一次检索：清空搜索但不触发重复刷新
        const QSignalBlocker blocker(m_searchEdit);
        m_searchEdit->clear();
    }
    refresh();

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
}

void ClipboardPanel::refresh()
{
    if (m_host == nullptr || m_list == nullptr) {
        return;
    }

    const qint64 previousId = currentEntryId();
    const QList<ClipboardEntry> entries =
        m_host->entries(m_searchEdit->text(), kEntryLimit);

    m_list->clear();
    for (const ClipboardEntry& entry : entries) {
        const QString text = QStringLiteral("%1%2\n%3")
                                 .arg(entry.pinned ? QStringLiteral("★ ") : QString(),
                                      clipboard_text::preview(entry.text, 140),
                                      clipboard_text::timeLabel(entry.createdAt));
        auto* item = new QListWidgetItem(text, m_list);
        item->setData(Qt::UserRole, entry.id);
        item->setData(Qt::UserRole + 1, entry.pinned);
        item->setToolTip(entry.text.left(4000));
    }

    bool restored = false;
    if (previousId != 0) {
        for (int row = 0; row < m_list->count(); ++row) {
            if (m_list->item(row)->data(Qt::UserRole).toLongLong() == previousId) {
                m_list->setCurrentRow(row);
                restored = true;
                break;
            }
        }
    }
    if (!restored && m_list->count() > 0) {
        m_list->setCurrentRow(0);
    }

    const bool isEmpty = entries.isEmpty();
    m_list->setVisible(!isEmpty);
    m_emptyLabel->setVisible(isEmpty);
}

bool ClipboardPanel::eventFilter(QObject* watched, QEvent* event)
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
        acceptCurrent(!(key->modifiers() & Qt::ControlModifier));
        return true;
    case Qt::Key_Delete:
        deleteCurrent();
        return true;
    case Qt::Key_P:
        if (key->modifiers() & Qt::ControlModifier) {
            togglePinCurrent();
            return true;
        }
        break;
    case Qt::Key_Up:
    case Qt::Key_Down:
        // 搜索框里按方向键：把焦点留给输入框，只移动列表选择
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

qint64 ClipboardPanel::currentEntryId() const
{
    const QListWidgetItem* item = m_list->currentItem();
    return (item != nullptr) ? item->data(Qt::UserRole).toLongLong() : 0;
}

void ClipboardPanel::acceptCurrent(bool paste)
{
    const qint64 id = currentEntryId();
    if (id == 0) {
        return;
    }

    hide();
    emit entryAccepted(id, paste && m_pasteSupported);
}

void ClipboardPanel::deleteCurrent()
{
    const qint64 id = currentEntryId();
    if (id == 0 || m_host == nullptr) {
        return;
    }
    m_host->removeEntry(id);
    refresh();
}

void ClipboardPanel::togglePinCurrent()
{
    const qint64 id = currentEntryId();
    const QListWidgetItem* item = m_list->currentItem();
    if (id == 0 || item == nullptr || m_host == nullptr) {
        return;
    }

    m_host->setPinned(id, !item->data(Qt::UserRole + 1).toBool());
    refresh();
}

void ClipboardPanel::moveSelection(int delta)
{
    const int count = m_list->count();
    if (count == 0) {
        return;
    }

    int row = m_list->currentRow() + delta;
    row = qBound(0, row, count - 1);
    m_list->setCurrentRow(row);
    m_list->scrollToItem(m_list->currentItem());
}

void ClipboardPanel::setPasteSupported(bool supported)
{
    if (m_pasteSupported == supported) {
        return;
    }
    m_pasteSupported = supported;
    updateHint();
}

void ClipboardPanel::updateHint()
{
    m_hintLabel->setText(
        m_pasteSupported
            ? QStringLiteral("↑↓ 选择 · Enter 粘贴 · Ctrl+Enter 仅复制 · Del 删除 · Ctrl+P 置顶")
            : QStringLiteral("↑↓ 选择 · Enter 仅复制 · Del 删除 · Ctrl+P 置顶"
                             "（没有可粘贴的目标窗口或平台不支持）"));
}
