#include "window/resize_grip.h"

#include <QMouseEvent>

namespace litetools {

ResizeGrip::ResizeGrip(Qt::Edges edges, QWidget* parent)
    : QWidget(parent)
    , m_edges(edges)
{
    setAttribute(Qt::WA_NoSystemBackground, true);
    setMouseTracking(false);

    const bool horizontal = (edges & (Qt::LeftEdge | Qt::RightEdge)) != 0;
    const bool vertical = (edges & (Qt::TopEdge | Qt::BottomEdge)) != 0;

    if (horizontal && vertical) {
        const bool sameDirection = ((edges & Qt::LeftEdge) && (edges & Qt::TopEdge))
                                   || ((edges & Qt::RightEdge) && (edges & Qt::BottomEdge));
        setCursor(sameDirection ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor);
    } else if (horizontal) {
        setCursor(Qt::SizeHorCursor);
    } else {
        setCursor(Qt::SizeVerCursor);
    }
}

void ResizeGrip::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event)
    // 纯热区，不绘制内容
}

void ResizeGrip::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    m_pressGlobalPosition = event->globalPos();
    m_startGeometry = window()->geometry();
    event->accept();
}

void ResizeGrip::mouseMoveEvent(QMouseEvent* event)
{
    if (!(event->buttons() & Qt::LeftButton)) {
        QWidget::mouseMoveEvent(event);
        return;
    }

    QWidget* target = window();
    const QPoint delta = event->globalPos() - m_pressGlobalPosition;

    int left = m_startGeometry.left();
    int top = m_startGeometry.top();
    int right = m_startGeometry.right();
    int bottom = m_startGeometry.bottom();

    if (m_edges & Qt::LeftEdge) {
        left += delta.x();
    }
    if (m_edges & Qt::RightEdge) {
        right += delta.x();
    }
    if (m_edges & Qt::TopEdge) {
        top += delta.y();
    }
    if (m_edges & Qt::BottomEdge) {
        bottom += delta.y();
    }

    // 夹紧最小尺寸，并保持"对边不动"
    const QSize minimum = target->minimumSize();
    if ((right - left + 1) < minimum.width()) {
        if (m_edges & Qt::LeftEdge) {
            left = right - minimum.width() + 1;
        } else {
            right = left + minimum.width() - 1;
        }
    }
    if ((bottom - top + 1) < minimum.height()) {
        if (m_edges & Qt::TopEdge) {
            top = bottom - minimum.height() + 1;
        } else {
            bottom = top + minimum.height() - 1;
        }
    }

    target->setGeometry(QRect(QPoint(left, top), QPoint(right, bottom)));
    event->accept();
}

void ResizeGrip::mouseReleaseEvent(QMouseEvent* event)
{
    event->accept();
}

} // namespace litetools
