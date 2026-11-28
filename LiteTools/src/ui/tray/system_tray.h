#ifndef LITETOOLS_UI_SYSTEM_TRAY_H
#define LITETOOLS_UI_SYSTEM_TRAY_H

#include <QObject>
#include <QString>

class QAction;
class QMenu;
class QSystemTrayIcon;

namespace litetools {

class SettingsStore;

/*!
    \brief 系统托盘入口。

    职责只有三件事：

      · 提供托盘图标与右键菜单（显示主窗口 / 两个"隐藏到托盘"开关 / 退出）；
      · 把用户意图以信号的形式抛给窗口层，自己不操作窗口、不决定程序是否退出；
      · 持久化两个开关，键为 `window/closeToTray`、`window/minimizeToTray`。

    可用性：`isAvailable() == false` 表示当前桌面没有托盘宿主
    （例如未装扩展的 GNOME、部分 Wayland 合成器）。这时窗口层必须
    退回"关闭即退出"的行为，绝不能把窗口藏起来又没有入口再叫回来。

    \note 托盘图标优先用 `:/icons/app.svg`；SVG 插件缺失时改用手绘图标，
          避免"图标不可见 + 窗口已隐藏"导致程序失联。
*/
class SystemTray : public QObject
{
    Q_OBJECT

public:
    explicit SystemTray(SettingsStore* settings, QObject* parent = nullptr);
    ~SystemTray() override;

    //! 托盘图标是否已创建（当前桌面是否支持托盘）
    bool isAvailable() const { return m_icon != nullptr; }

    bool closeToTray() const;
    bool minimizeToTray() const;

    //! 显示托盘图标；重复调用无副作用
    void show();

    //! 托盘气泡提示；不支持气泡或图标未显示时静默忽略
    void showBalloon(const QString& title, const QString& message);

signals:
    void showWindowRequested();
    void quitRequested();

private:
    void buildMenu();
    void setCloseToTray(bool enabled);
    void setMinimizeToTray(bool enabled);

    SettingsStore* m_settings = nullptr;
    QSystemTrayIcon* m_icon = nullptr;
    QMenu* m_menu = nullptr;
    QAction* m_showAction = nullptr;
    QAction* m_closeToTrayAction = nullptr;
    QAction* m_minimizeToTrayAction = nullptr;
    QAction* m_quitAction = nullptr;
};

} // namespace litetools

#endif // LITETOOLS_UI_SYSTEM_TRAY_H
