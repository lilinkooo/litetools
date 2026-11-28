#ifndef LITETOOLS_PLUGIN_ISYSTEM_INTEGRATION_H
#define LITETOOLS_PLUGIN_ISYSTEM_INTEGRATION_H

#include <QKeySequence>
#include <QString>
#include <QtGlobal>

#include <functional>

namespace litetools {
namespace plugin {

/*!
    \brief 全局快捷键。

    与 QShortcut 的区别：即使应用没有焦点，按键也会被系统转交给宿主，
    因此可以做到"在任意窗口按快捷键唤起工具面板"。

    约定：

      · 同一插件同一时刻只保留一个注册，重复注册等价于先注销再注册；
      · 回调在 GUI 线程执行，回调里不得长时间阻塞；
      · 组合键必须至少包含 Ctrl / Alt / Meta 之一（纯 Shift 或单键会被拒绝），
        否则会抢占正常输入；
      · 平台不支持时 `registerShortcut()` 返回 false 并写回原因，
        插件必须能降级（例如只保留页面内的局部快捷键）。
*/
class IGlobalShortcut
{
public:
    virtual ~IGlobalShortcut() = default;

    /*!
        \brief 注册全局快捷键（替换旧注册）。

        \param sequence   快捷键，取第一组；例如 Ctrl+Alt+V
        \param onTriggered 触发回调（GUI 线程）
        \param errorMessage 失败原因
    */
    virtual bool registerShortcut(const QKeySequence& sequence,
                                  std::function<void()> onTriggered,
                                  QString* errorMessage = nullptr) = 0;

    virtual void unregisterShortcut() = 0;

    //! 当前已注册的快捷键；未注册时为空
    virtual QKeySequence shortcut() const = 0;

    virtual bool isSupported() const = 0;

    //! 后端名称，用于日志与排障：win32-registerhotkey / x11-xgrabkey / unavailable
    virtual QString backendName() const = 0;
};

/*!
    \brief 向其它窗口注入输入（用于"选中记录即粘贴"）。

    典型流程（插件侧）：

        const quintptr target = injector->captureForegroundWindow();  // 面板显示前
        ...
        panel->hide();
        injector->restoreForegroundWindow(target);
        // 等 60~120ms 让窗口管理器完成焦点切换
        injector->sendPaste();

    句柄语义：`captureForegroundWindow()` 的返回值是不透明值，只在同一次
    "唤起 → 选择 → 粘贴"流程内有效；窗口关闭或进程退出后失效。
*/
class IInputInjector
{
public:
    virtual ~IInputInjector() = default;

    //! 当前平台是否支持模拟粘贴
    virtual bool isPasteSupported() const = 0;

    //! 不支持时的原因（支持时为空）
    virtual QString unsupportedReason() const = 0;

    //! 记录当前前台窗口；返回 0 表示无法获取
    virtual quintptr captureForegroundWindow() = 0;

    //! 把系统焦点还给 captureForegroundWindow() 记录的窗口
    virtual bool restoreForegroundWindow(quintptr handle) = 0;

    //! 向当前前台窗口注入 Ctrl+V
    virtual bool sendPaste() = 0;

    virtual QString backendName() const = 0;
};

} // namespace plugin
} // namespace litetools

#endif // LITETOOLS_PLUGIN_ISYSTEM_INTEGRATION_H
