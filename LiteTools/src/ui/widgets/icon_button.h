#ifndef LITETOOLS_UI_ICON_BUTTON_H
#define LITETOOLS_UI_ICON_BUTTON_H

#include <QAbstractButton>

namespace litetools {

class ThemeManager;

/*!
    \brief 自绘图标按钮（标题栏最小化/最大化/关闭等）。

    颜色全部取自主题令牌：常态 text-secondary、悬停 text-primary，
    关闭按钮悬停时使用 danger 底色，避免"点错关闭"。

    \note 使用 QAbstractButton 而不是 QPushButton：后者会把 QSS 的
          内边距/边框算进尺寸，自绘时反而要反复对抗。
*/
class IconButton : public QAbstractButton
{
    Q_OBJECT

public:
    enum class Glyph {
        Minimize,
        Maximize,
        Restore,
        Close
    };

    IconButton(Glyph glyph, ThemeManager* theme, QWidget* parent = nullptr);

    void setGlyph(Glyph glyph);

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    Glyph m_glyph;
    ThemeManager* m_theme = nullptr;
};

} // namespace litetools

#endif // LITETOOLS_UI_ICON_BUTTON_H
