#ifndef LITETOOLS_CORE_PLATFORM_INPUT_INJECTOR_H
#define LITETOOLS_CORE_PLATFORM_INPUT_INJECTOR_H

#include <QString>
#include <QtGlobal>

#include <memory>

#include "litetools/plugin/ISystemIntegration.h"

namespace litetools {

/*!
    \brief 输入注入服务：把焦点交还给原窗口并模拟 Ctrl+V。

    平台实现：

      · Windows：`SetForegroundWindow` + `SendInput`；
      · Linux/X11：运行期 dlopen `libXtst` 的 `XTestFakeKeyEvent`，
        焦点用 `XGetInputFocus` / `XSetInputFocus` 记录与恢复；
      · Wayland：返回不支持（XWayland 下模拟事件到不了原生 Wayland 窗口，
        这里不做"看起来能用"的承诺）。

    \note 句柄是 `quintptr`，插件只透传、不解释。
*/
class InputInjectorService final : public plugin::IInputInjector
{
public:
    InputInjectorService();
    ~InputInjectorService() override;

    bool isPasteSupported() const override;
    QString unsupportedReason() const override;

    quintptr captureForegroundWindow() override;
    bool restoreForegroundWindow(quintptr handle) override;
    bool sendPaste() override;

    QString backendName() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PLATFORM_INPUT_INJECTOR_H
