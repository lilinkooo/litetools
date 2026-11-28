#include "widgets/toast.h"

#include "theme/theme_manager.h"

#include <QEvent>
#include <QFontMetrics>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPainter>
#include <QPropertyAnimation>
#include <QTimer>
#include <QVBoxLayout>

namespace litetools {

Toast::Toast(QWidget* parent, ThemeManager* theme)
    : QWidget(parent)
    , m_theme(theme)
{
    setObjectName(QStringLiteral("toast"));
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 10, 18, 10);
    layout->setSpacing(3);

    m_titleLabel = new QLabel(this);
    m_titleLabel->setObjectName(QStringLiteral("toastTitle"));
    QFont titleFont = m_titleLabel->font();
    titleFont.setPixelSize(theme != nullptr ? theme->metric(QStringLiteral("font-md"), 13) : 13);
    titleFont.setBold(true);
    m_titleLabel->setFont(titleFont);

    m_messageLabel = new QLabel(this);
    m_messageLabel->setObjectName(QStringLiteral("toastMessage"));
    m_messageLabel->setWordWrap(true);

    layout->addWidget(m_titleLabel);
    layout->addWidget(m_messageLabel);

    m_effect = new QGraphicsOpacityEffect(this);
    m_effect->setOpacity(0.0);
    setGraphicsEffect(m_effect);

    m_animation = new QPropertyAnimation(m_effect, "opacity", this);
    connect(m_animation, &QPropertyAnimation::finished, this, [this]() {
        if (m_fadingOut) {
            hide();
        }
    });

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(3200);
    connect(m_hideTimer, &QTimer::timeout, this, &Toast::startFadeOut);

    if (m_theme != nullptr) {
        connect(m_theme, &ThemeManager::themeChanged, this, [this]() { update(); });
    }

    if (parent != nullptr) {
        // 窗口缩放时保持贴底居中（Toast 不在布局里，位置需自己跟）
        parent->installEventFilter(this);
    }

    hide();
}

void Toast::showMessage(const QString& title, const QString& message, int level)
{
    m_level = level;

    m_titleLabel->setText(title);
    m_titleLabel->setVisible(!title.isEmpty());

    m_messageLabel->setText(message);

    const int textWidth = QFontMetrics(m_messageLabel->font()).horizontalAdvance(message);
    const int toastWidth = qBound(260, textWidth + 44, 460);
    m_messageLabel->setFixedWidth(toastWidth - 40);

    adjustSize();
    placeAtBottomCenter();

    m_fadingOut = false;
    m_animation->stop();
    m_effect->setOpacity(0.0);

    show();
    raise();
    startFadeIn();

    m_hideTimer->start();
}

void Toast::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor background = (m_theme != nullptr)
                                  ? m_theme->color(QStringLiteral("bg-elevated"))
                                  : palette().color(QPalette::ToolTipBase);
    const QColor border = (m_theme != nullptr)
                              ? m_theme->color(QStringLiteral("border-default"))
                              : palette().color(QPalette::Mid);

    QColor accent = (m_theme != nullptr)
                        ? m_theme->color(QStringLiteral("accent"))
                        : palette().color(QPalette::Highlight);
    if (m_theme != nullptr) {
        switch (m_level) {
        case 1: accent = m_theme->color(QStringLiteral("success"), accent); break;
        case 2: accent = m_theme->color(QStringLiteral("warning"), accent); break;
        case 3: accent = m_theme->color(QStringLiteral("danger"), accent); break;
        default: break;
        }
    }

    const QRectF body = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setPen(QPen(border, 1));
    painter.setBrush(background);
    painter.drawRoundedRect(body, 8, 8);

    // 左侧级别色条
    painter.setPen(Qt::NoPen);
    painter.setBrush(accent);
    painter.drawRoundedRect(QRectF(body.left() + 1, body.top() + 1, 4, body.height() - 2), 2, 2);
}

void Toast::placeAtBottomCenter()
{
    QWidget* parent = parentWidget();
    if (parent == nullptr) {
        return;
    }

    const QRect area = parent->rect();
    const int x = area.left() + (area.width() - width()) / 2;
    const int y = area.bottom() - height() - 28;
    move(x, y);
}

bool Toast::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize && isVisible()) {
        placeAtBottomCenter();
    }
    return QWidget::eventFilter(watched, event);
}

void Toast::startFadeIn()
{
    m_animation->setDuration(140);
    m_animation->setStartValue(0.0);
    m_animation->setEndValue(1.0);
    m_animation->start();
}

void Toast::startFadeOut()
{
    if (!isVisible()) {
        return;
    }

    m_fadingOut = true;
    m_animation->stop();
    m_animation->setDuration(180);
    m_animation->setStartValue(m_effect->opacity());
    m_animation->setEndValue(0.0);
    m_animation->start();
}

} // namespace litetools
