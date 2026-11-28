#include "widgets/icon_button.h"

#include "theme/theme_manager.h"

#include <QColor>
#include <QPainter>
#include <QPen>

namespace litetools {

IconButton::IconButton(Glyph glyph, ThemeManager* theme, QWidget* parent)
    : QAbstractButton(parent)
    , m_glyph(glyph)
    , m_theme(theme)
{
    setFixedSize(40, 28);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_Hover, true);

    if (m_theme != nullptr) {
        connect(m_theme, &ThemeManager::themeChanged, this, [this]() { update(); });
    }
}

void IconButton::setGlyph(Glyph glyph)
{
    if (m_glyph == glyph) {
        return;
    }
    m_glyph = glyph;
    update();
}

void IconButton::enterEvent(QEvent* event)
{
    QAbstractButton::enterEvent(event);
    update();
}

void IconButton::leaveEvent(QEvent* event)
{
    QAbstractButton::leaveEvent(event);
    update();
}

void IconButton::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    const bool isClose = (m_glyph == Glyph::Close);
    const bool hovered = underMouse();

    QColor background = Qt::transparent;
    QColor foreground = QColor(QStringLiteral("#8A94A0"));

    if (m_theme != nullptr) {
        foreground = m_theme->color(QStringLiteral("text-secondary"), foreground);
        if (isDown()) {
            background = isClose ? m_theme->color(QStringLiteral("danger"))
                                 : m_theme->color(QStringLiteral("bg-pressed"));
        } else if (hovered) {
            background = isClose ? m_theme->color(QStringLiteral("danger"))
                                 : m_theme->color(QStringLiteral("bg-hover"));
        }
        if (hovered || isDown()) {
            foreground = isClose ? m_theme->color(QStringLiteral("text-inverse"), foreground)
                                 : m_theme->color(QStringLiteral("text-primary"), foreground);
        }
    }

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (background.alpha() > 0) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(background);
        painter.drawRoundedRect(rect().adjusted(2, 2, -2, -2), 4, 4);
    }

    QPen pen(foreground);
    pen.setWidthF(1.2);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    const QPointF center = rect().center() + QPointF(0, 0.5);
    const qreal half = 4.0;

    switch (m_glyph) {
    case Glyph::Minimize:
        painter.drawLine(QPointF(center.x() - half, center.y() + 3),
                         QPointF(center.x() + half, center.y() + 3));
        break;
    case Glyph::Maximize:
        painter.drawRect(QRectF(center.x() - half, center.y() - half + 1,
                                half * 2, half * 2));
        break;
    case Glyph::Restore:
        painter.drawRect(QRectF(center.x() - half + 1, center.y() - half,
                                half * 2 - 2, half * 2 - 2));
        painter.drawLine(QPointF(center.x() - half + 3, center.y() - half + 1),
                         QPointF(center.x() - half + 3, center.y() - half - 1));
        painter.drawLine(QPointF(center.x() - half + 3, center.y() - half - 1),
                         QPointF(center.x() + half - 1, center.y() - half - 1));
        painter.drawLine(QPointF(center.x() + half - 1, center.y() - half - 1),
                         QPointF(center.x() + half - 1, center.y() - half + 2));
        break;
    case Glyph::Close:
        painter.drawLine(QPointF(center.x() - half, center.y() - half),
                         QPointF(center.x() + half, center.y() + half));
        painter.drawLine(QPointF(center.x() + half, center.y() - half),
                         QPointF(center.x() - half, center.y() + half));
        break;
    }
}

} // namespace litetools
