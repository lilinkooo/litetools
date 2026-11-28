#include "platform/global_shortcut.h"

#include "log/logger.h"
#include "platform/session.h"
#include "platform/x11_runtime.h"

#include <QAbstractNativeEventFilter>
#include <QByteArray>
#include <QCoreApplication>
#include <QHash>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QSharedPointer>
#include <QThread>
#include <QWaitCondition>

#include <atomic>
#include <utility>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  ifndef MOD_NOREPEAT
#    define MOD_NOREPEAT 0x4000
#  endif
#endif

namespace litetools {

struct GlobalShortcutService::Impl
{
    //! 每个服务实例的唯一编号；平台后端用它判断"谁占着这个快捷键"
    int ownerId = 0;

    //! Windows: RegisterHotKey 返回的 id；其它平台不用
    int nativeId = 0;
};

namespace {

const QString kShortcutLogCategory = QStringLiteral("lt.platform.shortcut");

/*!
    \brief 进程级"owner id -> 回调"注册表。

    原生后端（Win32 / X11）自己也会保存回调，但 Wayland 等"外部快捷键桥"
    只能把命令传回主进程，主进程需要一个不依赖平台后端的入口找到对应插件。
    注册表只保存回调副本，不持有插件的生命周期。
*/
QHash<int, std::function<void()>>& externalShortcutCallbacks()
{
    static QHash<int, std::function<void()>> callbacks;
    return callbacks;
}

QMutex& externalShortcutMutex()
{
    static QMutex mutex;
    return mutex;
}

void rememberExternalShortcut(int ownerId, const std::function<void()>& callback)
{
    if (ownerId <= 0 || !callback) {
        return;
    }
    QMutexLocker locker(&externalShortcutMutex());
    externalShortcutCallbacks().insert(ownerId, callback);
}

void forgetExternalShortcut(int ownerId)
{
    QMutexLocker locker(&externalShortcutMutex());
    externalShortcutCallbacks().remove(ownerId);
}

} // namespace

#ifdef Q_OS_WIN
namespace {

UINT virtualKeyForQtKey(int key)
{
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        return static_cast<UINT>('A' + (key - Qt::Key_A));
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        return static_cast<UINT>('0' + (key - Qt::Key_0));
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        return static_cast<UINT>(VK_F1 + (key - Qt::Key_F1));
    }

    switch (key) {
    case Qt::Key_Space:      return VK_SPACE;
    case Qt::Key_Tab:        return VK_TAB;
    case Qt::Key_Return:
    case Qt::Key_Enter:      return VK_RETURN;
    case Qt::Key_Escape:     return VK_ESCAPE;
    case Qt::Key_Backspace:  return VK_BACK;
    case Qt::Key_Delete:     return VK_DELETE;
    case Qt::Key_Insert:     return VK_INSERT;
    case Qt::Key_Home:       return VK_HOME;
    case Qt::Key_End:        return VK_END;
    case Qt::Key_PageUp:     return VK_PRIOR;
    case Qt::Key_PageDown:   return VK_NEXT;
    case Qt::Key_Left:       return VK_LEFT;
    case Qt::Key_Right:      return VK_RIGHT;
    case Qt::Key_Up:         return VK_UP;
    case Qt::Key_Down:       return VK_DOWN;
    case Qt::Key_Semicolon:  return VK_OEM_1;
    case Qt::Key_Equal:      return VK_OEM_PLUS;
    case Qt::Key_Comma:      return VK_OEM_COMMA;
    case Qt::Key_Minus:      return VK_OEM_MINUS;
    case Qt::Key_Period:     return VK_OEM_PERIOD;
    case Qt::Key_Slash:      return VK_OEM_2;
    case Qt::Key_QuoteLeft:  return VK_OEM_3;
    case Qt::Key_BracketLeft: return VK_OEM_4;
    case Qt::Key_Backslash:  return VK_OEM_5;
    case Qt::Key_BracketRight: return VK_OEM_6;
    case Qt::Key_Apostrophe: return VK_OEM_7;
    default:
        return 0;
    }
}

bool parseSequence(const QKeySequence& sequence,
                   UINT* modifiers,
                   UINT* virtualKey,
                   QString* errorMessage)
{
    if (sequence.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("快捷键为空。");
        }
        return false;
    }

    const int combined = sequence[0];
    const Qt::KeyboardModifiers qtModifiers =
        Qt::KeyboardModifiers(combined & Qt::KeyboardModifierMask);

    if (!(qtModifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("全局快捷键必须包含 Ctrl、Alt 或 Meta 之一。");
        }
        return false;
    }

    UINT mods = MOD_NOREPEAT;
    if (qtModifiers & Qt::ControlModifier) {
        mods |= MOD_CONTROL;
    }
    if (qtModifiers & Qt::AltModifier) {
        mods |= MOD_ALT;
    }
    if (qtModifiers & Qt::ShiftModifier) {
        mods |= MOD_SHIFT;
    }
    if (qtModifiers & Qt::MetaModifier) {
        mods |= MOD_WIN;
    }

    const UINT vk = virtualKeyForQtKey(combined & ~Qt::KeyboardModifierMask);
    if (vk == 0) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("当前实现不支持该按键作为全局快捷键。");
        }
        return false;
    }

    *modifiers = mods;
    *virtualKey = vk;
    return true;
}

/*!
    \brief 进程级 Windows 热键路由。

    `RegisterHotKey(nullptr, ...)` 把 `WM_HOTKEY` 投递到线程消息队列，
    因此一个原生事件过滤器就能服务所有插件；id 用于区分回调。
*/
class HotkeyRouter final : public QObject, public QAbstractNativeEventFilter
{
public:
    static HotkeyRouter& instance()
    {
        static HotkeyRouter router;
        return router;
    }

    int add(const QKeySequence& sequence,
            std::function<void()> callback,
            QString* errorMessage)
    {
        UINT modifiers = 0;
        UINT virtualKey = 0;
        if (!parseSequence(sequence, &modifiers, &virtualKey, errorMessage)) {
            return 0;
        }

        if (m_nextId >= 0xBFFF) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("可用热键 id 已耗尽。");
            }
            return 0;
        }
        const int id = m_nextId++;

        if (!::RegisterHotKey(nullptr, id, modifiers, virtualKey)) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral(
                                    "RegisterHotKey 失败（错误码 %1），"
                                    "该组合可能已被其它程序占用。")
                                    .arg(static_cast<int>(::GetLastError()));
            }
            return 0;
        }

        m_handlers.insert(id, std::move(callback));
        return id;
    }

    void remove(int id)
    {
        if (id <= 0) {
            return;
        }
        m_handlers.remove(id);
        ::UnregisterHotKey(nullptr, id);
    }

    bool nativeEventFilter(const QByteArray& eventType,
                           void* message,
                           long* result) override
    {
        // Qt 会把窗口消息与线程消息分别以 windows_generic_MSG /
        // windows_dispatcher_MSG 交给过滤器；RegisterHotKey(nullptr, ...) 的
        // WM_HOTKEY 属于线程消息，两种都接受以免平台实现变化后静默失效。
        if (eventType != QByteArrayLiteral("windows_generic_MSG")
            && eventType != QByteArrayLiteral("windows_dispatcher_MSG")) {
            return false;
        }

        MSG* msg = static_cast<MSG*>(message);
        if (msg == nullptr || msg->message != WM_HOTKEY) {
            return false;
        }

        const auto it = m_handlers.constFind(static_cast<int>(msg->wParam));
        if (it == m_handlers.constEnd()) {
            return false;
        }

        if (result != nullptr) {
            *result = 0;
        }
        const std::function<void()> callback = it.value();
        if (callback) {
            callback();
        }
        return true;
    }

private:
    HotkeyRouter()
    {
        if (QCoreApplication::instance() != nullptr) {
            QCoreApplication::instance()->installNativeEventFilter(this);
        }
    }

    QHash<int, std::function<void()>> m_handlers;
    int m_nextId = 0x4C54; // 'LT'：小于 0xBFFF，且不易与其它模块的 id 冲突
};

} // namespace
#endif // Q_OS_WIN

#ifdef Q_OS_LINUX
namespace {

constexpr unsigned int kShiftMask = 1u << 0;
constexpr unsigned int kLockMask = 1u << 1;
constexpr unsigned int kControlMask = 1u << 2;
constexpr unsigned int kMod1Mask = 1u << 3;  // Alt
constexpr unsigned int kMod2Mask = 1u << 4;  // NumLock（常见布局）
constexpr unsigned int kMod4Mask = 1u << 6;  // Super / Meta
constexpr unsigned int kComparedMask = kShiftMask | kControlMask | kMod1Mask | kMod4Mask;

//! Xlib 默认错误处理器会直接终止进程，抓取失败(BadAccess)必须自己吞掉
int g_lastXError = 0;
int ignoreXError(void*, void*)
{
    g_lastXError = 1;
    return 0;
}

QString keysymNameForQtKey(int key)
{
    if (key >= Qt::Key_A && key <= Qt::Key_Z) {
        const ushort code = static_cast<ushort>('a' + (key - Qt::Key_A));
        return QString(QChar(code));
    }
    if (key >= Qt::Key_0 && key <= Qt::Key_9) {
        const ushort code = static_cast<ushort>('0' + (key - Qt::Key_0));
        return QString(QChar(code));
    }
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24) {
        return QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
    }

    switch (key) {
    case Qt::Key_Space:       return QStringLiteral("space");
    case Qt::Key_Tab:         return QStringLiteral("Tab");
    case Qt::Key_Return:
    case Qt::Key_Enter:       return QStringLiteral("Return");
    case Qt::Key_Escape:      return QStringLiteral("Escape");
    case Qt::Key_Backspace:   return QStringLiteral("BackSpace");
    case Qt::Key_Delete:      return QStringLiteral("Delete");
    case Qt::Key_Insert:      return QStringLiteral("Insert");
    case Qt::Key_Home:        return QStringLiteral("Home");
    case Qt::Key_End:         return QStringLiteral("End");
    case Qt::Key_PageUp:      return QStringLiteral("Prior");
    case Qt::Key_PageDown:    return QStringLiteral("Next");
    case Qt::Key_Left:        return QStringLiteral("Left");
    case Qt::Key_Right:       return QStringLiteral("Right");
    case Qt::Key_Up:          return QStringLiteral("Up");
    case Qt::Key_Down:        return QStringLiteral("Down");
    case Qt::Key_Semicolon:   return QStringLiteral("semicolon");
    case Qt::Key_Equal:       return QStringLiteral("equal");
    case Qt::Key_Comma:       return QStringLiteral("comma");
    case Qt::Key_Minus:       return QStringLiteral("minus");
    case Qt::Key_Period:      return QStringLiteral("period");
    case Qt::Key_Slash:       return QStringLiteral("slash");
    case Qt::Key_QuoteLeft:   return QStringLiteral("grave");
    case Qt::Key_BracketLeft: return QStringLiteral("bracketleft");
    case Qt::Key_Backslash:   return QStringLiteral("backslash");
    case Qt::Key_BracketRight: return QStringLiteral("bracketright");
    case Qt::Key_Apostrophe:  return QStringLiteral("apostrophe");
    default:
        return QString();
    }
}

bool parseSequence(const QKeySequence& sequence,
                   QString* keysymName,
                   unsigned int* modifiers,
                   QString* errorMessage)
{
    if (sequence.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("快捷键为空。");
        }
        return false;
    }

    const int combined = sequence[0];
    const Qt::KeyboardModifiers qtModifiers =
        Qt::KeyboardModifiers(combined & Qt::KeyboardModifierMask);

    if (!(qtModifiers & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("全局快捷键必须包含 Ctrl、Alt 或 Meta 之一。");
        }
        return false;
    }

    unsigned int mods = 0;
    if (qtModifiers & Qt::ControlModifier) {
        mods |= kControlMask;
    }
    if (qtModifiers & Qt::AltModifier) {
        mods |= kMod1Mask;
    }
    if (qtModifiers & Qt::ShiftModifier) {
        mods |= kShiftMask;
    }
    if (qtModifiers & Qt::MetaModifier) {
        mods |= kMod4Mask;
    }

    const QString name = keysymNameForQtKey(combined & ~Qt::KeyboardModifierMask);
    if (name.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("当前实现不支持该按键作为全局快捷键。");
        }
        return false;
    }

    *keysymName = name;
    *modifiers = mods;
    return true;
}

//! 抓取时把 CapsLock / NumLock 也覆盖掉，否则开着大写锁定时快捷键会失效
int modifierVariants(unsigned int modifiers, unsigned int* out)
{
    out[0] = modifiers;
    out[1] = modifiers | kLockMask;
    out[2] = modifiers | kMod2Mask;
    out[3] = modifiers | kLockMask | kMod2Mask;
    return 4;
}

/*!
    \brief X11 热键线程。

    为什么独立线程：`XNextEvent` 会阻塞，放在 GUI 线程会让界面在事件到来前
    无法响应；而 Xlib 连接只允许一个线程使用，因此连接、抓取、读事件全部
    收在同一个线程里，回调再切回 GUI 线程。

    为什么用轮询而不是 select：不引入额外头文件的前提下拿不到 Display 的 fd，
    `XPending` + 10ms 休眠已经足够（按键延迟远小于人类感知阈值）。
*/
class X11HotkeyThread final : public QThread
{
public:
    static X11HotkeyThread& instance()
    {
        static X11HotkeyThread thread;
        return thread;
    }

    bool registerHotkey(int owner,
                        const QKeySequence& sequence,
                        std::function<void()> callback,
                        QString* errorMessage);

    void unregisterHotkey(int owner);

    //! 退出前停止线程（由 aboutToQuit 调用）
    void shutdown();

protected:
    void run() override;

private:
    struct Request
    {
        enum Type {
            Register,
            Unregister
        };

        Type type = Register;
        int owner = 0;
        QString keysymName;
        unsigned int modifiers = 0;
        std::function<void()> callback;
        bool done = false;
        bool ok = false;
        QString error;
    };

    struct Grab
    {
        bool active = false;
        int owner = 0;
        int keycode = 0;
        unsigned int modifiers = 0;
        std::function<void()> callback;
    };

    X11HotkeyThread() = default;
    ~X11HotkeyThread() override { shutdown(); }

    bool ensureRunning(QString* errorMessage);
    bool submit(const QSharedPointer<Request>& request, QString* errorMessage);
    void processRequest(x11::DisplayHandle* display, Request* request);
    void installGrab(x11::DisplayHandle* display, const Grab& grab);
    void releaseGrab(x11::DisplayHandle* display, Grab& grab);
    void releaseAllGrabs(x11::DisplayHandle* display);
    void drainEvents(x11::DisplayHandle* display);

    QMutex m_mutex;
    QWaitCondition m_readyCondition;
    QWaitCondition m_doneCondition;
    QSharedPointer<Request> m_pendingRequest;

    //! 按 owner 保存的抓取表：每个插件一个组合键，互不干扰
    QHash<int, Grab> m_grabs;
    bool m_ready = false;
    bool m_available = false;
    bool m_stop = false;
    bool m_shutdownHookInstalled = false;
    QString m_startupError;
};

bool X11HotkeyThread::ensureRunning(QString* errorMessage)
{
    QMutexLocker locker(&m_mutex);

    if (m_stop) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("X11 快捷键后端已停止。");
        }
        return false;
    }

    if (!m_ready && !isRunning()) {
        start();
    }

    while (!m_ready) {
        if (!m_readyCondition.wait(&m_mutex, 4000)) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("等待 X11 快捷键后端启动超时。");
            }
            return false;
        }
    }

    if (!m_available) {
        if (errorMessage != nullptr) {
            *errorMessage = m_startupError;
        }
        return false;
    }

    if (!m_shutdownHookInstalled && QCoreApplication::instance() != nullptr) {
        m_shutdownHookInstalled = true;
        QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
                         QCoreApplication::instance(), []() {
                             X11HotkeyThread::instance().shutdown();
                         }, Qt::DirectConnection);
    }

    return true;
}

bool X11HotkeyThread::submit(const QSharedPointer<Request>& request, QString* errorMessage)
{
    QMutexLocker locker(&m_mutex);

    if (m_pendingRequest) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("已有快捷键请求正在处理中。");
        }
        return false;
    }

    m_pendingRequest = request;

    while (!request->done) {
        if (!m_doneCondition.wait(&m_mutex, 5000)) {
            if (m_pendingRequest == request) {
                m_pendingRequest.clear();
            }
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("等待 X11 快捷键后端响应超时。");
            }
            return false;
        }
    }

    if (!request->ok) {
        if (errorMessage != nullptr) {
            *errorMessage = request->error;
        }
        return false;
    }
    return true;
}

bool X11HotkeyThread::registerHotkey(int owner,
                                     const QKeySequence& sequence,
                                     std::function<void()> callback,
                                     QString* errorMessage)
{
    QString keysymName;
    unsigned int modifiers = 0;
    if (!parseSequence(sequence, &keysymName, &modifiers, errorMessage)) {
        return false;
    }

    if (!ensureRunning(errorMessage)) {
        return false;
    }

    QSharedPointer<Request> request(new Request);
    request->type = Request::Register;
    request->owner = owner;
    request->keysymName = keysymName;
    request->modifiers = modifiers;
    request->callback = std::move(callback);
    return submit(request, errorMessage);
}

void X11HotkeyThread::unregisterHotkey(int owner)
{
    {
        QMutexLocker locker(&m_mutex);
        if (!isRunning() || m_stop) {
            return;
        }
    }

    QSharedPointer<Request> request(new Request);
    request->type = Request::Unregister;
    request->owner = owner;
    QString ignored;
    submit(request, &ignored);
}

void X11HotkeyThread::shutdown()
{
    {
        QMutexLocker locker(&m_mutex);
        if (!isRunning()) {
            return;
        }
        m_stop = true;
    }
    wait(1500);
}

void X11HotkeyThread::installGrab(x11::DisplayHandle* display, const Grab& grab)
{
    x11::Runtime& x11 = x11::Runtime::instance();
    const x11::WindowId root = x11.rootWindow(display);

    unsigned int variants[4];
    const int count = modifierVariants(grab.modifiers, variants);
    for (int index = 0; index < count; ++index) {
        x11.grabKey(display, grab.keycode, variants[index], root,
                    1, // owner_events = True
                    1, // GrabModeAsync
                    1  // GrabModeAsync
        );
    }
}

void X11HotkeyThread::releaseGrab(x11::DisplayHandle* display, Grab& grab)
{
    if (!grab.active) {
        return;
    }

    x11::Runtime& x11 = x11::Runtime::instance();
    const x11::WindowId root = x11.rootWindow(display);

    unsigned int variants[4];
    const int count = modifierVariants(grab.modifiers, variants);
    for (int index = 0; index < count; ++index) {
        x11.ungrabKey(display, grab.keycode, variants[index], root);
    }
    x11.sync(display);

    grab = Grab();
}

void X11HotkeyThread::releaseAllGrabs(x11::DisplayHandle* display)
{
    for (auto it = m_grabs.begin(); it != m_grabs.end(); ++it) {
        releaseGrab(display, it.value());
    }
    m_grabs.clear();
}

void X11HotkeyThread::processRequest(x11::DisplayHandle* display, Request* request)
{
    x11::Runtime& x11 = x11::Runtime::instance();

    bool ok = false;
    QString error;

    if (request->type == Request::Register) {
        // 同一 owner 重复注册等价于替换：先释放旧抓取
        auto existing = m_grabs.find(request->owner);
        if (existing != m_grabs.end()) {
            releaseGrab(display, existing.value());
            m_grabs.erase(existing);
        }

        const QByteArray name = request->keysymName.toLatin1();
        const x11::KeySym keysym = x11.keysymFromName(name.constData());
        const int keycode = (keysym != 0) ? x11.keycodeForKeysym(display, keysym) : 0;

        if (keycode == 0) {
            error = QStringLiteral("当前键盘布局不支持该按键：%1")
                        .arg(request->keysymName);
        } else {
            Grab grab;
            grab.active = true;
            grab.owner = request->owner;
            grab.keycode = keycode;
            grab.modifiers = request->modifiers;
            grab.callback = request->callback;

            g_lastXError = 0;
            installGrab(display, grab);
            x11.sync(display);

            if (g_lastXError != 0) {
                releaseGrab(display, grab);
                error = QStringLiteral("快捷键已被其它程序占用。");
            } else {
                m_grabs.insert(request->owner, grab);
                ok = true;
            }
        }
    } else {
        auto existing = m_grabs.find(request->owner);
        if (existing != m_grabs.end()) {
            releaseGrab(display, existing.value());
            m_grabs.erase(existing);
        }
        ok = true;
    }

    QMutexLocker locker(&m_mutex);
    request->ok = ok;
    request->error = error;
    request->done = true;
    m_doneCondition.wakeAll();
}

void X11HotkeyThread::drainEvents(x11::DisplayHandle* display)
{
    x11::Runtime& x11 = x11::Runtime::instance();

    x11::EventBuffer buffer;
    while (x11.pending(display) > 0) {
        if (x11.nextEvent(display, &buffer) != 0) {
            break;
        }

        const auto* event = reinterpret_cast<const x11::KeyPressEvent*>(&buffer);
        if (event->type != 2) { // KeyPress
            continue;
        }
        if (m_grabs.isEmpty()) {
            continue;
        }

        // 多个插件各自抓取不同组合：按 keycode + 修饰键匹配对应回调
        for (auto it = m_grabs.cbegin(); it != m_grabs.cend(); ++it) {
            const Grab& grab = it.value();
            if (!grab.active) {
                continue;
            }
            if (event->keycode != static_cast<unsigned int>(grab.keycode)) {
                continue;
            }
            if ((event->state & kComparedMask) != grab.modifiers) {
                continue;
            }

            const std::function<void()> callback = grab.callback;
            QObject* context = QCoreApplication::instance();
            if (callback && context != nullptr) {
                QMetaObject::invokeMethod(context, callback, Qt::QueuedConnection);
            }
            break;
        }
    }
}

void X11HotkeyThread::run()
{
    x11::Runtime& x11 = x11::Runtime::instance();

    QString loadError;
    x11::DisplayHandle* display = nullptr;
    if (x11.load(&loadError)) {
        display = x11.openDisplay();
    }

    {
        QMutexLocker locker(&m_mutex);
        m_ready = true;
        m_available = (display != nullptr);
        if (!m_available) {
            m_startupError = loadError.isEmpty()
                                 ? QStringLiteral("无法连接 X11 显示"
                                                  "（Wayland 会话不支持全局快捷键）。")
                                 : loadError;
        }
        m_readyCondition.wakeAll();
    }

    if (display == nullptr) {
        return;
    }

    const x11::Runtime::ErrorHandler previousHandler = x11.setErrorHandler(&ignoreXError);

    while (true) {
        QSharedPointer<Request> request;
        {
            QMutexLocker locker(&m_mutex);
            if (m_stop) {
                break;
            }
            request = m_pendingRequest;
            m_pendingRequest.clear();
        }

        if (request) {
            processRequest(display, request.data());
        }

        drainEvents(display);
        msleep(10);
    }

    releaseAllGrabs(display);
    x11.setErrorHandler(previousHandler);
    x11.closeDisplay(display);
}

} // namespace
#endif // Q_OS_LINUX

int GlobalShortcutService::nextOwnerId()
{
    static std::atomic<int> counter{0};
    return ++counter;
}

GlobalShortcutService::GlobalShortcutService(QObject* parent)
    : QObject(parent)
    , m_impl(std::make_unique<Impl>())
{
    m_impl->ownerId = nextOwnerId();
}

GlobalShortcutService::~GlobalShortcutService()
{
    unregisterShortcut();
}

bool GlobalShortcutService::registerShortcut(const QKeySequence& sequence,
                                             std::function<void()> onTriggered,
                                             QString* errorMessage)
{
    unregisterShortcut();

    if (!onTriggered) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("快捷键回调为空。");
        }
        return false;
    }

    // 原生后端会拿走回调；外部快捷键桥需要一份独立副本，按 owner id 查找。
    const std::function<void()> externalCallback = onTriggered;

#if defined(Q_OS_WIN)
    const int id = HotkeyRouter::instance().add(sequence, std::move(onTriggered),
                                               errorMessage);
    if (id == 0) {
        return false;
    }
    m_impl->nativeId = id;
    m_shortcut = sequence;
    rememberExternalShortcut(m_impl->ownerId, externalCallback);
    logInfo(kShortcutLogCategory,
            QStringLiteral("已注册全局快捷键 %1（owner=%2，后端=%3）")
                .arg(sequence.toString(QKeySequence::NativeText))
                .arg(m_impl->ownerId)
                .arg(backendName()));
    return true;
#elif defined(Q_OS_LINUX)
    if (!isSupported()) {
        if (errorMessage != nullptr) {
            *errorMessage = isWaylandSession()
                                ? QStringLiteral("Wayland 会话不支持全局快捷键，"
                                                 "请在 X11 会话下使用。")
                                : QStringLiteral("当前会话没有 X11 显示，"
                                                 "无法注册全局快捷键。");
        }
        return false;
    }

    if (!X11HotkeyThread::instance().registerHotkey(m_impl->ownerId, sequence,
                                                    std::move(onTriggered),
                                                    errorMessage)) {
        return false;
    }
    m_shortcut = sequence;
    rememberExternalShortcut(m_impl->ownerId, externalCallback);
    logInfo(kShortcutLogCategory,
            QStringLiteral("已注册全局快捷键 %1（owner=%2，后端=%3）")
                .arg(sequence.toString(QKeySequence::NativeText))
                .arg(m_impl->ownerId)
                .arg(backendName()));
    return true;
#else
    Q_UNUSED(sequence)
    Q_UNUSED(onTriggered)
    Q_UNUSED(externalCallback)
    if (errorMessage != nullptr) {
        *errorMessage = QStringLiteral("当前平台不支持全局快捷键。");
    }
    return false;
#endif
}

void GlobalShortcutService::unregisterShortcut()
{
    m_shortcut = QKeySequence();
    forgetExternalShortcut(m_impl->ownerId);

#if defined(Q_OS_WIN)
    if (m_impl->nativeId != 0) {
        HotkeyRouter::instance().remove(m_impl->nativeId);
        m_impl->nativeId = 0;
    }
#elif defined(Q_OS_LINUX)
    X11HotkeyThread::instance().unregisterHotkey(m_impl->ownerId);
#endif
}

bool GlobalShortcutService::triggerShortcut(int ownerId)
{
    if (ownerId <= 0) {
        return false;
    }

    std::function<void()> callback;
    {
        QMutexLocker locker(&externalShortcutMutex());
        callback = externalShortcutCallbacks().value(ownerId);
    }

    if (!callback) {
        logInfo(kShortcutLogCategory,
                QStringLiteral("外部快捷键请求没有对应的回调：owner=%1（插件可能已停用）")
                    .arg(ownerId));
        return false;
    }

    QCoreApplication* application = QCoreApplication::instance();
    if (application == nullptr) {
        logWarn(kShortcutLogCategory,
                QStringLiteral("外部快捷键请求无法执行：QCoreApplication 不存在。"));
        return false;
    }

    logInfo(kShortcutLogCategory,
            QStringLiteral("外部快捷键触发：owner=%1").arg(ownerId));

    if (QThread::currentThread() == application->thread()) {
        callback();
        return true;
    }

    if (!QMetaObject::invokeMethod(application, callback, Qt::QueuedConnection)) {
        logWarn(kShortcutLogCategory,
                QStringLiteral("外部快捷键请求无法投递到 GUI 线程：owner=%1").arg(ownerId));
        return false;
    }
    return true;
}

bool GlobalShortcutService::isSupported() const
{
#if defined(Q_OS_WIN)
    return true;
#elif defined(Q_OS_LINUX)
    return !isWaylandSession() && !qEnvironmentVariableIsEmpty("DISPLAY");
#else
    return false;
#endif
}

QString GlobalShortcutService::backendName() const
{
#if defined(Q_OS_WIN)
    return QStringLiteral("win32-registerhotkey");
#elif defined(Q_OS_LINUX)
    return isWaylandSession() ? QStringLiteral("unavailable-wayland")
                              : QStringLiteral("x11-xgrabkey");
#else
    return QStringLiteral("unavailable");
#endif
}

} // namespace litetools
