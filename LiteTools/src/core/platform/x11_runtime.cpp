#include "platform/x11_runtime.h"

namespace litetools {
namespace x11 {
namespace {

//! 解析一个符号；缺失时记录名字并返回 nullptr
template <typename FunctionPointer>
FunctionPointer resolve(QLibrary* library, const char* symbol, QString* missing)
{
    const QFunctionPointer address = library->resolve(symbol);
    if (address == nullptr) {
        if (missing != nullptr && missing->isEmpty()) {
            *missing = QString::fromLatin1(symbol);
        }
        return nullptr;
    }
    return reinterpret_cast<FunctionPointer>(address);
}

} // namespace

Runtime& Runtime::instance()
{
    static Runtime runtime;
    return runtime;
}

bool Runtime::load(QString* errorMessage)
{
    if (m_loaded) {
        return true;
    }

    if (m_library.isLoaded()) {
        m_library.unload();
    }

    m_library.setFileName(QStringLiteral("libX11.so.6"));
    if (!m_library.load()) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("无法加载 libX11.so.6：%1")
                                .arg(m_library.errorString());
        }
        return false;
    }

    QString missing;
    m_openDisplay = resolve<OpenDisplayFn>(&m_library, "XOpenDisplay", &missing);
    m_closeDisplay = resolve<CloseDisplayFn>(&m_library, "XCloseDisplay", &missing);
    m_rootWindow = resolve<RootWindowFn>(&m_library, "XDefaultRootWindow", &missing);
    m_grabKey = resolve<GrabKeyFn>(&m_library, "XGrabKey", &missing);
    m_ungrabKey = resolve<UngrabKeyFn>(&m_library, "XUngrabKey", &missing);
    m_stringToKeysym = resolve<StringToKeysymFn>(&m_library, "XStringToKeysym", &missing);
    m_keysymToKeycode = resolve<KeysymToKeycodeFn>(&m_library, "XKeysymToKeycode", &missing);
    m_sync = resolve<SyncFn>(&m_library, "XSync", &missing);
    m_flush = resolve<FlushFn>(&m_library, "XFlush", &missing);
    m_pending = resolve<PendingFn>(&m_library, "XPending", &missing);
    m_nextEvent = resolve<NextEventFn>(&m_library, "XNextEvent", &missing);
    m_getInputFocus = resolve<GetInputFocusFn>(&m_library, "XGetInputFocus", &missing);
    m_setInputFocus = resolve<SetInputFocusFn>(&m_library, "XSetInputFocus", &missing);
    m_setErrorHandler = resolve<SetErrorHandlerFn>(&m_library, "XSetErrorHandler", &missing);

    if (!missing.isEmpty()) {
        m_library.unload();
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("libX11 缺少符号：%1").arg(missing);
        }
        return false;
    }

    m_loaded = true;
    return true;
}

DisplayHandle* Runtime::openDisplay()
{
    return (m_openDisplay != nullptr) ? m_openDisplay(nullptr) : nullptr;
}

void Runtime::closeDisplay(DisplayHandle* display)
{
    if ((m_closeDisplay != nullptr) && (display != nullptr)) {
        m_closeDisplay(display);
    }
}

WindowId Runtime::rootWindow(DisplayHandle* display)
{
    return (m_rootWindow != nullptr && display != nullptr) ? m_rootWindow(display) : 0;
}

int Runtime::grabKey(DisplayHandle* display,
                     int keycode,
                     unsigned int modifiers,
                     WindowId root,
                     int ownerEvents,
                     int pointerMode,
                     int keyboardMode)
{
    if (m_grabKey == nullptr) {
        return 0;
    }
    return m_grabKey(display, keycode, modifiers, root, ownerEvents, pointerMode, keyboardMode);
}

int Runtime::ungrabKey(DisplayHandle* display,
                       int keycode,
                       unsigned int modifiers,
                       WindowId root)
{
    if (m_ungrabKey == nullptr) {
        return 0;
    }
    return m_ungrabKey(display, keycode, modifiers, root);
}

KeySym Runtime::keysymFromName(const char* name)
{
    return (m_stringToKeysym != nullptr) ? m_stringToKeysym(name) : 0;
}

int Runtime::keycodeForKeysym(DisplayHandle* display, KeySym keysym)
{
    return (m_keysymToKeycode != nullptr) ? m_keysymToKeycode(display, keysym) : 0;
}

int Runtime::sync(DisplayHandle* display)
{
    return (m_sync != nullptr) ? m_sync(display, 0) : 0;
}

int Runtime::flush(DisplayHandle* display)
{
    return (m_flush != nullptr) ? m_flush(display) : 0;
}

int Runtime::pending(DisplayHandle* display)
{
    return (m_pending != nullptr) ? m_pending(display) : 0;
}

int Runtime::nextEvent(DisplayHandle* display, EventBuffer* event)
{
    return (m_nextEvent != nullptr) ? m_nextEvent(display, event) : 1;
}

int Runtime::getInputFocus(DisplayHandle* display, WindowId* focus)
{
    int revertTo = 0;
    if (m_getInputFocus == nullptr || display == nullptr || focus == nullptr) {
        return 0;
    }
    return m_getInputFocus(display, focus, &revertTo);
}

int Runtime::setInputFocus(DisplayHandle* display,
                           WindowId focus,
                           int revertTo,
                           unsigned long time)
{
    if (m_setInputFocus == nullptr) {
        return 0;
    }
    return m_setInputFocus(display, focus, revertTo, time);
}

Runtime::ErrorHandler Runtime::setErrorHandler(ErrorHandler handler)
{
    return (m_setErrorHandler != nullptr) ? m_setErrorHandler(handler) : nullptr;
}

} // namespace x11
} // namespace litetools
