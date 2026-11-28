#ifndef LITETOOLS_UI_SWITCH_BUTTON_H
#define LITETOOLS_UI_SWITCH_BUTTON_H

#include <QAbstractButton>

class QPropertyAnimation;

namespace litetools {

class ThemeManager;

/*!
    \brief 自绘开关（QAbstractButton + 位置动画）。

    用 `position`（0=关，1=开）驱动滑块位置，`QPropertyAnimation` 做 160ms 过渡；
    颜色取主题令牌：开=accent，关=border-strong；滑块用 text-inverse/白色。

    \note 继承 QAbstractButton 而不是 QCheckBox：后者在 QSS 下的指示器难以做成
          圆角滑块，自绘更可控，也与其它自绘控件一致。
*/
class SwitchButton : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal position READ position WRITE setPosition)

public:
    explicit SwitchButton(ThemeManager* theme, QWidget* parent = nullptr);

    QSize sizeHint() const override;

    qreal position() const { return m_position; }
    void setPosition(qreal position);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void animateToChecked(bool checked);

    ThemeManager* m_theme = nullptr;
    QPropertyAnimation* m_animation = nullptr;
    qreal m_position = 0.0;
};

} // namespace litetools

#endif // LITETOOLS_UI_SWITCH_BUTTON_H
