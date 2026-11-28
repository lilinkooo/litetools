#include "widgets/switch_button.h"

#include "theme/theme_manager.h"

#include <QAbstractAnimation>
#include <QPainter>
#include <QPropertyAnimation>

namespace litetools {

SwitchButton::SwitchButton(ThemeManager* theme, QWidget* parent)
    : QAbstractButton(parent)
    , m_theme(theme)
{
    setCheckable(true);
    setFixedSize(42, 24);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover, true);

    m_animation = new QPropertyAnimation(this, "position", this);
    m_animation->setDuration(160);
    m_animation->setEasingCurve(QEasingCurve::OutCubic);

    connect(this, &QAbstractButton::toggled, this, &SwitchButton::animateToChecked);

    if (m_theme != nullptr) {
        connect(m_theme, &ThemeManager::themeChanged, this, [this]() { update(); });
    }
}

QSize SwitchButton::sizeHint() const
{
    return QSize(42, 24);
}

void SwitchButton::setPosition(qreal position)
{
    const qreal clamped = qBound(0.0, position, 1.0);
    if (qFuzzyCompare(clamped, m_position)) {
        return;
    }
    m_position = clamped;
    update();
}

void SwitchButton::animateToChecked(bool checked)
{
    m_animation->stop();
    m_animation->setStartValue(m_position);
    m_animation->setEndValue(checked ? 1.0 : 0.0);
    m_animation->start();
}

void SwitchButton::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF track = rect().adjusted(1, 3, -1, -3);

    QColor trackColor = palette().color(QPalette::Mid);
    QColor knobColor = Qt::white;

    if (m_theme != nullptr) {
        trackColor = isChecked() ? m_theme->color(QStringLiteral("accent"), trackColor)
                                 : m_theme->color(QStringLiteral("border-strong"), trackColor);
        knobColor = m_theme->color(QStringLiteral("text-inverse"), knobColor);
        if (isChecked()) {
            knobColor = Qt::white;
        }
    } else {
        trackColor = isChecked() ? palette().color(QPalette::Highlight)
                                 : palette().color(QPalette::Mid);
    }

    painter.setPen(Qt::NoPen);
    painter.setBrush(trackColor);
    painter.drawRoundedRect(track, track.height() / 2.0, track.height() / 2.0);

    // 动画进行中用 position；静止时直接跟随 checked，
    // 保证外部 setChecked()（未触发动画）也能显示正确状态。
    const qreal knobPosition =
        (m_animation->state() == QAbstractAnimation::Running)
            ? m_position
            : (isChecked() ? 1.0 : 0.0);

    const qreal knobDiameter = track.height() - 4.0;
    const qreal travel = track.width() - knobDiameter - 4.0;
    const qreal knobX = track.left() + 2.0 + travel * knobPosition;

    painter.setBrush(knobColor);
    painter.drawEllipse(QRectF(knobX, track.top() + 2.0, knobDiameter, knobDiameter));

    if (hasFocus()) {
        QPen focusPen(m_theme != nullptr ? m_theme->color(QStringLiteral("border-focus"))
                                         : palette().color(QPalette::Highlight));
        focusPen.setWidthF(1.0);
        painter.setPen(focusPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 11, 11);
    }
}

} // namespace litetools
