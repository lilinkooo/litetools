#ifndef LITETOOLS_CORE_PLATFORM_SESSION_H
#define LITETOOLS_CORE_PLATFORM_SESSION_H

#include <QString>
#include <QtGlobal>

namespace litetools {

/*!
    \brief 当前桌面会话是否 Wayland。

    注意：装了 XWayland 的 Wayland 会话里 `DISPLAY` 同样存在，
    所以不能用 `DISPLAY` 是否为空来判断；这里以 `WAYLAND_DISPLAY`
    与 `XDG_SESSION_TYPE` 为准，宁可保守地报"不支持"，也不要给出
    一个按了没反应的快捷键。
*/
inline bool isWaylandSession()
{
#if defined(Q_OS_LINUX)
    const QString sessionType = qEnvironmentVariable("XDG_SESSION_TYPE").toLower();
    return !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
           || sessionType == QLatin1String("wayland");
#else
    return false;
#endif
}

} // namespace litetools

#endif // LITETOOLS_CORE_PLATFORM_SESSION_H
