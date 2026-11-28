#ifndef LITETOOLS_CORE_PLATFORM_X11_RUNTIME_H
#define LITETOOLS_CORE_PLATFORM_X11_RUNTIME_H

#include <QLibrary>
#include <QString>
#include <QtGlobal>

namespace litetools {
namespace x11 {

// X11 类型：这里不 include <X11/Xlib.h>，避免给构建引入 libx11-dev 依赖。
using DisplayHandle = void;
using WindowId = unsigned long;
using KeySym = unsigned long;

/*!
    \brief XEvent 的保守缓冲区。

    `XEvent` 在 64 位 Linux 上是 24 个 long（192 字节）；Xlib 会把事件写进
    调用方提供的这块内存，因此缓冲区只能大不能小。
*/
struct EventBuffer
{
    long data[24];
};

//! KeyPress 事件的最小投影（与 XKeyEvent 的前缀布局一致）
struct KeyPressEvent
{
    int type;
    unsigned long serial;
    int send_event;
    void* display;
    WindowId window;
    WindowId root;
    WindowId subwindow;
    unsigned long time;
    int x;
    int y;
    int x_root;
    int y_root;
    unsigned int state;
    unsigned int keycode;
    int same_screen;
};

/*!
    \brief 运行期加载的 libX11 子集。

    为什么不直接链接 X11：

      · 构建机不一定装 libx11-dev，而程序在无 X11 的会话（Wayland）里也必须能启动；
      · 只用 10 来个符号，`QLibrary` 已经够用，动态库缺失时返回 false 即可降级。

    \note 进程内单例：Xlib 的错误处理器是全局的，多处各自安装会互相覆盖。
*/
class Runtime
{
public:
    using ErrorHandler = int (*)(void*, void*);

    static Runtime& instance();

    //! 加载 libX11；失败时写回原因（可重复调用）
    bool load(QString* errorMessage = nullptr);
    bool isLoaded() const { return m_loaded; }

    DisplayHandle* openDisplay();
    void closeDisplay(DisplayHandle* display);

    WindowId rootWindow(DisplayHandle* display);

    //! 抓取/释放某个 keycode + 修饰键组合；返回 Xlib 的调用返回值
    int grabKey(DisplayHandle* display,
                int keycode,
                unsigned int modifiers,
                WindowId root,
                int ownerEvents,
                int pointerMode,
                int keyboardMode);
    int ungrabKey(DisplayHandle* display,
                  int keycode,
                  unsigned int modifiers,
                  WindowId root);

    KeySym keysymFromName(const char* name);
    int keycodeForKeysym(DisplayHandle* display, KeySym keysym);

    //! 强制与服务端同步（XGrabKey 的错误是异步返回的，必须 sync 后才能判断）
    int sync(DisplayHandle* display);
    int flush(DisplayHandle* display);
    int pending(DisplayHandle* display);
    int nextEvent(DisplayHandle* display, EventBuffer* event);

    int getInputFocus(DisplayHandle* display, WindowId* focus);
    int setInputFocus(DisplayHandle* display,
                      WindowId focus,
                      int revertTo,
                      unsigned long time);

    //! 安装/恢复全局错误处理器；返回旧处理器
    ErrorHandler setErrorHandler(ErrorHandler handler);

private:
    Runtime() = default;
    ~Runtime() = default;
    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;

    QLibrary m_library;
    bool m_loaded = false;

    using OpenDisplayFn = DisplayHandle* (*)(const char*);
    using CloseDisplayFn = int (*)(DisplayHandle*);
    using RootWindowFn = WindowId (*)(DisplayHandle*);
    using GrabKeyFn = int (*)(DisplayHandle*, int, unsigned int, WindowId,
                              int, int, int);
    using UngrabKeyFn = int (*)(DisplayHandle*, int, unsigned int, WindowId);
    using StringToKeysymFn = KeySym (*)(const char*);
    using KeysymToKeycodeFn = int (*)(DisplayHandle*, KeySym);
    using SyncFn = int (*)(DisplayHandle*, int);
    using FlushFn = int (*)(DisplayHandle*);
    using PendingFn = int (*)(DisplayHandle*);
    using NextEventFn = int (*)(DisplayHandle*, void*);
    using GetInputFocusFn = int (*)(DisplayHandle*, WindowId*, int*);
    using SetInputFocusFn = int (*)(DisplayHandle*, WindowId, int, unsigned long);
    using SetErrorHandlerFn = ErrorHandler (*)(ErrorHandler);

    OpenDisplayFn m_openDisplay = nullptr;
    CloseDisplayFn m_closeDisplay = nullptr;
    RootWindowFn m_rootWindow = nullptr;
    GrabKeyFn m_grabKey = nullptr;
    UngrabKeyFn m_ungrabKey = nullptr;
    StringToKeysymFn m_stringToKeysym = nullptr;
    KeysymToKeycodeFn m_keysymToKeycode = nullptr;
    SyncFn m_sync = nullptr;
    FlushFn m_flush = nullptr;
    PendingFn m_pending = nullptr;
    NextEventFn m_nextEvent = nullptr;
    GetInputFocusFn m_getInputFocus = nullptr;
    SetInputFocusFn m_setInputFocus = nullptr;
    SetErrorHandlerFn m_setErrorHandler = nullptr;
};

} // namespace x11
} // namespace litetools

#endif // LITETOOLS_CORE_PLATFORM_X11_RUNTIME_H
