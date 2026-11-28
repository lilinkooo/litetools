#include "platform/input_injector.h"

#include "platform/session.h"
#include "platform/x11_runtime.h"

#include <QLibrary>
#include <QString>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#endif

namespace litetools {

#ifdef Q_OS_WIN

struct InputInjectorService::Impl
{
};

#elif defined(Q_OS_LINUX)

struct InputInjectorService::Impl
{
    using FakeKeyFn = int (*)(x11::DisplayHandle*, unsigned int, int, unsigned long);

    x11::Runtime* runtime = nullptr;
    x11::DisplayHandle* display = nullptr;
    QLibrary xtst;
    FakeKeyFn fakeKey = nullptr;

    bool ensureLoaded(QString* errorMessage)
    {
        if (display != nullptr && fakeKey != nullptr) {
            return true;
        }

        if (runtime == nullptr) {
            runtime = &x11::Runtime::instance();
        }
        if (!runtime->isLoaded()) {
            QString error;
            if (!runtime->load(&error)) {
                if (errorMessage != nullptr) {
                    *errorMessage = error;
                }
                return false;
            }
        }

        if (display == nullptr) {
            display = runtime->openDisplay();
            if (display == nullptr) {
                if (errorMessage != nullptr) {
                    *errorMessage = QStringLiteral("无法连接 X11 显示。");
                }
                return false;
            }
        }

        if (fakeKey == nullptr) {
            if (!xtst.isLoaded()) {
                xtst.setFileName(QStringLiteral("libXtst.so.6"));
                if (!xtst.load()) {
                    if (errorMessage != nullptr) {
                        *errorMessage = QStringLiteral("无法加载 libXtst.so.6（XTest 扩展）：%1")
                                            .arg(xtst.errorString());
                    }
                    return false;
                }
            }
            fakeKey = reinterpret_cast<FakeKeyFn>(xtst.resolve("XTestFakeKeyEvent"));
            if (fakeKey == nullptr) {
                if (errorMessage != nullptr) {
                    *errorMessage = QStringLiteral("libXtst 缺少符号 XTestFakeKeyEvent。");
                }
                return false;
            }
        }

        return true;
    }
};

#else

struct InputInjectorService::Impl
{
};

#endif

InputInjectorService::InputInjectorService()
    : m_impl(std::make_unique<Impl>())
{
}

InputInjectorService::~InputInjectorService()
{
#if defined(Q_OS_LINUX)
    if (m_impl->runtime != nullptr && m_impl->display != nullptr) {
        m_impl->runtime->closeDisplay(m_impl->display);
        m_impl->display = nullptr;
    }
#endif
}

bool InputInjectorService::isPasteSupported() const
{
#if defined(Q_OS_WIN)
    return true;
#elif defined(Q_OS_LINUX)
    if (isWaylandSession()) {
        return false;
    }
    return m_impl->ensureLoaded(nullptr);
#else
    return false;
#endif
}

QString InputInjectorService::unsupportedReason() const
{
#if defined(Q_OS_WIN)
    return QString();
#elif defined(Q_OS_LINUX)
    if (isWaylandSession()) {
        return QStringLiteral("Wayland 会话不支持模拟按键（XWayland 下也只对 X11 窗口有效）。");
    }
    QString error;
    if (!m_impl->ensureLoaded(&error)) {
        return error.isEmpty() ? QStringLiteral("X11/XTest 不可用，无法模拟粘贴。") : error;
    }
    return QString();
#else
    return QStringLiteral("当前平台不支持模拟粘贴。");
#endif
}

quintptr InputInjectorService::captureForegroundWindow()
{
#if defined(Q_OS_WIN)
    return reinterpret_cast<quintptr>(::GetForegroundWindow());
#elif defined(Q_OS_LINUX)
    if (!m_impl->ensureLoaded(nullptr)) {
        return 0;
    }
    x11::WindowId focus = 0;
    if (m_impl->runtime->getInputFocus(m_impl->display, &focus) == 0) {
        return 0;
    }
    return static_cast<quintptr>(focus);
#else
    return 0;
#endif
}

bool InputInjectorService::restoreForegroundWindow(quintptr handle)
{
    if (handle == 0) {
        return false;
    }

#if defined(Q_OS_WIN)
    HWND window = reinterpret_cast<HWND>(handle);
    if (::IsIconic(window)) {
        ::ShowWindow(window, SW_RESTORE);
    }
    return ::SetForegroundWindow(window) != FALSE;
#elif defined(Q_OS_LINUX)
    if (!m_impl->ensureLoaded(nullptr)) {
        return false;
    }
    x11::Runtime& x11 = *m_impl->runtime;
    // RevertToParent = 2，CurrentTime = 0
    x11.setInputFocus(m_impl->display, static_cast<x11::WindowId>(handle), 2, 0);
    x11.flush(m_impl->display);
    return true;
#else
    Q_UNUSED(handle)
    return false;
#endif
}

bool InputInjectorService::sendPaste()
{
#if defined(Q_OS_WIN)
    INPUT inputs[4] = {};

    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = VK_CONTROL;

    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = 'V';

    inputs[2].type = INPUT_KEYBOARD;
    inputs[2].ki.wVk = 'V';
    inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;

    inputs[3].type = INPUT_KEYBOARD;
    inputs[3].ki.wVk = VK_CONTROL;
    inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;

    return ::SendInput(4, inputs, sizeof(INPUT)) == 4;
#elif defined(Q_OS_LINUX)
    if (!m_impl->ensureLoaded(nullptr)) {
        return false;
    }

    x11::Runtime& x11 = *m_impl->runtime;
    const x11::KeySym controlKeysym = x11.keysymFromName("Control_L");
    const x11::KeySym vKeysym = x11.keysymFromName("v");
    if (controlKeysym == 0 || vKeysym == 0) {
        return false;
    }

    const int controlKeycode = x11.keycodeForKeysym(m_impl->display, controlKeysym);
    const int vKeycode = x11.keycodeForKeysym(m_impl->display, vKeysym);
    if (controlKeycode == 0 || vKeycode == 0) {
        return false;
    }

    m_impl->fakeKey(m_impl->display, static_cast<unsigned int>(controlKeycode), 1, 0);
    m_impl->fakeKey(m_impl->display, static_cast<unsigned int>(vKeycode), 1, 0);
    m_impl->fakeKey(m_impl->display, static_cast<unsigned int>(vKeycode), 0, 0);
    m_impl->fakeKey(m_impl->display, static_cast<unsigned int>(controlKeycode), 0, 0);
    x11.flush(m_impl->display);
    return true;
#else
    return false;
#endif
}

QString InputInjectorService::backendName() const
{
#if defined(Q_OS_WIN)
    return QStringLiteral("win32-sendinput");
#elif defined(Q_OS_LINUX)
    return isWaylandSession() ? QStringLiteral("unavailable-wayland")
                              : QStringLiteral("x11-xtest");
#else
    return QStringLiteral("unavailable");
#endif
}

} // namespace litetools
