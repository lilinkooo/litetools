#ifndef LITETOOLS_UI_RESIZE_GRIP_H
#define LITETOOLS_UI_RESIZE_GRIP_H

#include <QWidget>

namespace litetools {

/*!
    \brief 无边框窗口的边缘缩放热区（仅非 Windows 平台使用）。

    Windows 通过 nativeEvent 的 WM_NCHITTEST 交给系统处理缩放，
    不需要额外的子控件；Linux 等平台没有统一的原生命中测试，
    因此在窗口边缘放 8 个透明热区，按下的方向上调整窗口几何。

    热区只有 5px（角落 10px），且 `WA_TransparentForMouseEvents` 为 false、
    不绘制任何内容，对视觉与布局无侵入。
*/
class ResizeGrip : public QWidget
{
    Q_OBJECT

public:
    explicit ResizeGrip(Qt::Edges edges, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    Qt::Edges m_edges;
    QPoint m_pressGlobalPosition;
    QRect m_startGeometry;
};

} // namespace litetools

#endif // LITETOOLS_UI_RESIZE_GRIP_H
