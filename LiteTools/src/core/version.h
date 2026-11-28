#ifndef LITETOOLS_CORE_VERSION_H
#define LITETOOLS_CORE_VERSION_H

#include <QString>

//! 版本号唯一来源：修改这里即可，其余位置一律通过 versionString() 取值。
#define LT_VERSION_MAJOR 0
#define LT_VERSION_MINOR 1
#define LT_VERSION_PATCH 0
#define LT_VERSION_STRING "0.1.0"

namespace litetools {

//! 应用版本字符串，如 "0.1.0"
inline QString versionString()
{
    return QStringLiteral(LT_VERSION_STRING);
}

} // namespace litetools

#endif // LITETOOLS_CORE_VERSION_H
