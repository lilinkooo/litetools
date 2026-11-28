#include "tray/system_tray.h"

#include "config/settings_store.h"

#include <QAction>
#include <QColor>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QRectF>
#include <QSignalBlocker>
#include <QSystemTrayIcon>
#include <QTimer>

namespace litetools {
namespace {

const QString kCloseToTrayKey = QStringLiteral("window/closeToTray");
const QString kMinimizeToTrayKey = QStringLiteral("window/minimizeToTray");

QIcon makeTrayIcon()
{
    QIcon icon(QStringLiteral(":/icons/app.svg"));
    if (!icon.isNull()) {
        return icon;
    }

    // 没有 SVG 图片插件时退化为手绘图标。
    // 托盘图标是"窗口藏起来之后唯一的入口"，不能因为缺插件就变成透明。
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(QStringLiteral("#3B82F6")));
    painter.drawRoundedRect(QRectF(2, 2, 28, 28), 7, 7);

    painter.setBrush(QColor(QStringLiteral("#FFFFFF")));
    painter.drawRoundedRect(QRectF(9, 10, 14, 3.5), 1.75, 1.75);
    painter.drawRoundedRect(QRectF(9, 16, 10, 3.5), 1.75, 1.75);
    painter.drawRoundedRect(QRectF(9, 22, 12, 3.5), 1.75, 1.75);
    painter.end();

    return QIcon(pixmap);
}

} // namespace

SystemTray::SystemTray(SettingsStore* settings, QObject* parent)
    : QObject(parent)
    , m_settings(settings)
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        return;
    }

    m_icon = new QSystemTrayIcon(makeTrayIcon(), this);
    m_icon->setToolTip(QStringLiteral("LiteTools"));

    buildMenu();
    m_icon->setContextMenu(m_menu);

    connect(m_icon, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                // Windows 上右键菜单走 Context 分支；左键单击/双击都当作"叫回窗口"
                if (reason == QSystemTrayIcon::Trigger
                    || reason == QSystemTrayIcon::DoubleClick) {
                    emit showWindowRequested();
                }
            });

    // 设置页也能改这两个开关：保持托盘菜单勾选状态与设置一致
    if (m_settings != nullptr) {
        connect(m_settings, &SettingsStore::valueChanged, this, [this](const QString& key) {
            if (key != kCloseToTrayKey && key != kMinimizeToTrayKey) {
                return;
            }

            if (key == kCloseToTrayKey && m_closeToTrayAction != nullptr) {
                const QSignalBlocker blocker(m_closeToTrayAction);
                m_closeToTrayAction->setChecked(closeToTray());
            }
            if (key == kMinimizeToTrayKey && m_minimizeToTrayAction != nullptr) {
                const QSignalBlocker blocker(m_minimizeToTrayAction);
                m_minimizeToTrayAction->setChecked(minimizeToTray());
            }
        });
    }
}

SystemTray::~SystemTray()
{
    if (m_icon != nullptr) {
        m_icon->hide();
        m_icon->setContextMenu(nullptr);
    }
    // QSystemTrayIcon 不接管菜单的所有权，菜单也不是本对象的 QObject 子对象，
    // 因此必须显式释放；m_icon 由 QObject 父子关系回收。
    delete m_menu;
    m_menu = nullptr;
}

void SystemTray::buildMenu()
{
    m_menu = new QMenu();

    m_showAction = m_menu->addAction(QStringLiteral("显示主窗口"));
    // 菜单还处于弹出状态时抢焦点会被系统拒绝；等菜单收起后再恢复窗口。
    connect(m_showAction, &QAction::triggered, this, [this]() {
        QTimer::singleShot(0, this, [this]() { emit showWindowRequested(); });
    });

    m_menu->addSeparator();

    m_closeToTrayAction = m_menu->addAction(QStringLiteral("关闭窗口时隐藏到托盘"));
    m_closeToTrayAction->setCheckable(true);
    m_closeToTrayAction->setChecked(closeToTray());
    connect(m_closeToTrayAction, &QAction::toggled, this, &SystemTray::setCloseToTray);

    m_minimizeToTrayAction = m_menu->addAction(QStringLiteral("最小化时隐藏到托盘"));
    m_minimizeToTrayAction->setCheckable(true);
    m_minimizeToTrayAction->setChecked(minimizeToTray());
    connect(m_minimizeToTrayAction, &QAction::toggled, this, &SystemTray::setMinimizeToTray);

    m_menu->addSeparator();

    m_quitAction = m_menu->addAction(QStringLiteral("退出 LiteTools"));
    connect(m_quitAction, &QAction::triggered, this, &SystemTray::quitRequested);
}

bool SystemTray::closeToTray() const
{
    // 没有设置后端时按"最保守的期望"处理：关闭就藏到托盘，
    // 因为托盘已经可用，用户至少还能通过托盘找回窗口。
    return (m_settings == nullptr)
           || m_settings->value(kCloseToTrayKey, true).toBool();
}

bool SystemTray::minimizeToTray() const
{
    return (m_settings == nullptr)
           || m_settings->value(kMinimizeToTrayKey, true).toBool();
}

void SystemTray::show()
{
    if (m_icon != nullptr) {
        m_icon->show();
    }
}

void SystemTray::showBalloon(const QString& title, const QString& message)
{
    if (m_icon == nullptr || !m_icon->isVisible()) {
        return;
    }
    if (!QSystemTrayIcon::supportsMessages()) {
        return;
    }
    m_icon->showMessage(title, message, QSystemTrayIcon::Information, 4000);
}

void SystemTray::setCloseToTray(bool enabled)
{
    if (m_settings != nullptr) {
        m_settings->setValue(kCloseToTrayKey, enabled);
    }
    if (m_closeToTrayAction != nullptr && m_closeToTrayAction->isChecked() != enabled) {
        const QSignalBlocker blocker(m_closeToTrayAction);
        m_closeToTrayAction->setChecked(enabled);
    }
}

void SystemTray::setMinimizeToTray(bool enabled)
{
    if (m_settings != nullptr) {
        m_settings->setValue(kMinimizeToTrayKey, enabled);
    }
    if (m_minimizeToTrayAction != nullptr && m_minimizeToTrayAction->isChecked() != enabled) {
        const QSignalBlocker blocker(m_minimizeToTrayAction);
        m_minimizeToTrayAction->setChecked(enabled);
    }
}

} // namespace litetools
