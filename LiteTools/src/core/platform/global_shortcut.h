#ifndef LITETOOLS_CORE_PLATFORM_GLOBAL_SHORTCUT_H
#define LITETOOLS_CORE_PLATFORM_GLOBAL_SHORTCUT_H

#include <QKeySequence>
#include <QObject>
#include <QString>

#include <functional>
#include <memory>

#include "litetools/plugin/ISystemIntegration.h"

namespace litetools {

/*!
    \brief 全局快捷键服务（每个插件一个实例，底层共享进程级注册表）。

    平台实现：

      · Windows：`RegisterHotKey(nullptr, id, ...)` + 原生事件过滤器处理 `WM_HOTKEY`；
      · Linux/X11：运行期 dlopen `libX11`（不产生构建依赖），`XGrabKey` 抓取
        root 窗口，独立线程读取事件后切回 GUI 线程回调；
      · Wayland / 其它平台：`isSupported() == false`，注册直接失败并说明原因。

    设计取舍：

      · 只回调 `std::function`，不引入 Qt 信号，避免 SDK 依赖元对象机制；
      · 每个实例最多一个注册，重复注册等价于替换，插件不需要自己记句柄；
      · 组合键至少包含 Ctrl / Alt / Meta 之一：全局抢占单个按键会毁掉正常输入，
        这类错误在注册阶段就拒绝，而不是等用户发现键盘"坏了"。
*/
class GlobalShortcutService final : public QObject, public plugin::IGlobalShortcut
{
    Q_OBJECT

public:
    explicit GlobalShortcutService(QObject* parent = nullptr);
    ~GlobalShortcutService() override;

    bool registerShortcut(const QKeySequence& sequence,
                          std::function<void()> onTriggered,
                          QString* errorMessage = nullptr) override;
    void unregisterShortcut() override;

    QKeySequence shortcut() const override { return m_shortcut; }
    bool isSupported() const override;
    QString backendName() const override;

private:
    struct Impl;
    static int nextOwnerId();

    QKeySequence m_shortcut;
    std::unique_ptr<Impl> m_impl;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PLATFORM_GLOBAL_SHORTCUT_H
