#ifndef LITETOOLS_UI_TOAST_H
#define LITETOOLS_UI_TOAST_H

#include <QString>
#include <QWidget>

class QGraphicsOpacityEffect;
class QLabel;
class QPropertyAnimation;
class QTimer;

namespace litetools {

class ThemeManager;

/*!
    \brief 轻量浮层提示（Toast）。

    取代"插件直接弹 QMessageBox"的做法：非模态、自动消失、不抢焦点
    （`WA_TransparentForMouseEvents`），用于插件通知与宿主提示。

    实现要点：
      · 单个实例复用，避免频繁创建窗口；
      · 淡入 140ms / 停留 3.2s / 淡出 180ms；
      · 左侧色条按级别取令牌（info/success/warning/error）；
      · 位置跟随父控件底部居中，窗口缩放后下次显示时重新定位。
*/
class Toast : public QWidget
{
    Q_OBJECT

public:
    Toast(QWidget* parent, ThemeManager* theme);

    /*!
        \param level 0=Info 1=Success 2=Warning 3=Error（与
               plugin::NotificationLevel 的整型值对应）
    */
    void showMessage(const QString& title, const QString& message, int level);

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void placeAtBottomCenter();
    void startFadeIn();
    void startFadeOut();

    ThemeManager* m_theme = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_messageLabel = nullptr;
    QGraphicsOpacityEffect* m_effect = nullptr;
    QPropertyAnimation* m_animation = nullptr;
    QTimer* m_hideTimer = nullptr;
    int m_level = 0;
    bool m_fadingOut = false;
};

} // namespace litetools

#endif // LITETOOLS_UI_TOAST_H
