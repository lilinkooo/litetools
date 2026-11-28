#ifndef LITETOOLS_UI_TITLE_BAR_H
#define LITETOOLS_UI_TITLE_BAR_H

#include <QWidget>

class QLabel;

namespace litetools {

class IconButton;
class ThemeManager;

/*!
    \brief 自绘标题栏。

    职责：图标 / 标题 / 窗口按钮 / 拖动窗口。

    拖动在 Windows 上走 `WM_NCLBUTTONDOWN + HTCAPTION`（保留 Aero Snap），
    其它平台用"按下记录偏移 + 移动时 setWindowPos"的手工拖动
    （Qt 5.14 没有 QWindow::startSystemMove）。

    双击标题栏切换最大化；按钮状态由 MainWindow 通过 setMaximized() 同步。
*/
class TitleBar : public QWidget
{
    Q_OBJECT

public:
    explicit TitleBar(ThemeManager* theme, QWidget* parent = nullptr);

    void setMaximized(bool maximized);

signals:
    void minimizeRequested();
    void maximizeRestoreRequested();
    void closeRequested();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    ThemeManager* m_theme = nullptr;
    QLabel* m_titleLabel = nullptr;
    IconButton* m_minimizeButton = nullptr;
    IconButton* m_maximizeButton = nullptr;
    IconButton* m_closeButton = nullptr;

    bool m_dragging = false;
    QPoint m_dragOffset;
};

} // namespace litetools

#endif // LITETOOLS_UI_TITLE_BAR_H
