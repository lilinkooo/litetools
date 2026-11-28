#include "window/title_bar.h"

#include "theme/theme_manager.h"
#include "widgets/icon_button.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>

namespace litetools {

TitleBar::TitleBar(ThemeManager* theme, QWidget* parent)
    : QWidget(parent)
    , m_theme(theme)
{
    setFixedHeight(40);
    setObjectName(QStringLiteral("titleBar"));

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 0, 8, 0);
    layout->setSpacing(8);

    auto* iconLabel = new QLabel(this);
    const QIcon icon(QStringLiteral(":/icons/app.svg"));
    if (!icon.isNull()) {
        iconLabel->setPixmap(icon.pixmap(18, 18));
    }
    iconLabel->setFixedSize(18, 18);
    layout->addWidget(iconLabel);

    m_titleLabel = new QLabel(QStringLiteral("LiteTools"), this);
    QFont titleFont = m_titleLabel->font();
    titleFont.setPixelSize(m_theme != nullptr ? m_theme->metric(QStringLiteral("font-md"), 13) : 13);
    titleFont.setBold(true);
    m_titleLabel->setFont(titleFont);
    layout->addWidget(m_titleLabel);

    layout->addStretch(1);

    m_minimizeButton = new IconButton(IconButton::Glyph::Minimize, m_theme, this);
    m_maximizeButton = new IconButton(IconButton::Glyph::Maximize, m_theme, this);
    m_closeButton = new IconButton(IconButton::Glyph::Close, m_theme, this);
    m_minimizeButton->setToolTip(QStringLiteral("最小化"));
    m_maximizeButton->setToolTip(QStringLiteral("最大化"));
    m_closeButton->setToolTip(QStringLiteral("关闭"));

    layout->addWidget(m_minimizeButton, 0, Qt::AlignVCenter);
    layout->addWidget(m_maximizeButton, 0, Qt::AlignVCenter);
    layout->addWidget(m_closeButton, 0, Qt::AlignVCenter);

    connect(m_minimizeButton, &IconButton::clicked, this, &TitleBar::minimizeRequested);
    connect(m_maximizeButton, &IconButton::clicked, this, &TitleBar::maximizeRestoreRequested);
    connect(m_closeButton, &IconButton::clicked, this, &TitleBar::closeRequested);

    if (m_theme != nullptr) {
        connect(m_theme, &ThemeManager::themeChanged, this, [this]() { update(); });
    }
}

void TitleBar::setMaximized(bool maximized)
{
    m_maximizeButton->setGlyph(maximized ? IconButton::Glyph::Restore
                                         : IconButton::Glyph::Maximize);
    m_maximizeButton->setToolTip(maximized ? QStringLiteral("还原") : QStringLiteral("最大化"));
}

void TitleBar::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    const QColor background = (m_theme != nullptr)
                                  ? m_theme->color(QStringLiteral("bg-surface"))
                                  : palette().color(QPalette::Window);
    const QColor border = (m_theme != nullptr)
                              ? m_theme->color(QStringLiteral("border-subtle"))
                              : palette().color(QPalette::Mid);

    painter.fillRect(rect(), background);
    painter.setPen(border);
    painter.drawLine(0, height() - 1, width(), height() - 1);
}

void TitleBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    // 统一走手工拖动：Qt 5.14 没有 startSystemMove，而直接发 WM_NCLBUTTONDOWN
    // 依赖窗口样式，在纯无边框窗口上并不可靠。代价是暂无 Aero Snap，
    // 留到跨平台收尾步骤再补。
    m_dragging = true;
    m_dragOffset = event->globalPos() - window()->frameGeometry().topLeft();
}

void TitleBar::mouseMoveEvent(QMouseEvent* event)
{
    if (m_dragging && (event->buttons() & Qt::LeftButton)) {
        window()->move(event->globalPos() - m_dragOffset);
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TitleBar::mouseReleaseEvent(QMouseEvent* event)
{
    m_dragging = false;
    QWidget::mouseReleaseEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        emit maximizeRestoreRequested();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

} // namespace litetools
