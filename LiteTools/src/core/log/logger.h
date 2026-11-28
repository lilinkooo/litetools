#ifndef LITETOOLS_CORE_LOG_LOGGER_H
#define LITETOOLS_CORE_LOG_LOGGER_H

#include <QString>

/*!
    \file logger.h
    \brief 全局日志入口。

    实现基于 spdlog（header-only），并在安装时接管 Qt 的消息处理器，
    使 qDebug / qWarning 与业务日志走同一个出口。日志格式与滚动策略见
    docs/adr/0003-storage-and-logging.md §2。

    \note 本头文件刻意不包含 spdlog，避免把第三方头文件扩散到全工程。
*/

namespace litetools {

enum class LogLevel {
    Trace,
    Debug,
    Info,
    Warn,
    Error,
    Critical
};

/*!
    \brief 安装全局日志（文件滚动 + 控制台彩色），并接管 Qt 消息处理器。

    \param logDir   日志目录，必须已存在（由 AppPaths 创建）
    \param minLevel 输出级别下限；`--verbose` 时传 Debug
    \param errorMessage 失败原因（文件 sink 创建失败等）

    \return 是否至少有一个 sink 可用；返回 false 时调用方应降级运行，
            但仍可通过 logMessage() 输出到 stderr。
*/
bool installLogger(const QString& logDir, LogLevel minLevel, QString* errorMessage = nullptr);

//! 恢复 Qt 默认消息处理器并刷新、销毁 spdlog 全局 logger
void shutdownLogger();

//! 强制把缓冲区刷到磁盘（退出前、崩溃前调用）
void flushLogger();

//! 写一条带分类的日志（分类用于区分模块，如 "lt.db"、"lt.plugin.loader"）
void logMessage(LogLevel level, const QString& category, const QString& message);

inline void logTrace(const QString& category, const QString& message)
{
    logMessage(LogLevel::Trace, category, message);
}
inline void logDebug(const QString& category, const QString& message)
{
    logMessage(LogLevel::Debug, category, message);
}
inline void logInfo(const QString& category, const QString& message)
{
    logMessage(LogLevel::Info, category, message);
}
inline void logWarn(const QString& category, const QString& message)
{
    logMessage(LogLevel::Warn, category, message);
}
inline void logError(const QString& category, const QString& message)
{
    logMessage(LogLevel::Error, category, message);
}
inline void logCritical(const QString& category, const QString& message)
{
    logMessage(LogLevel::Critical, category, message);
}

} // namespace litetools

#endif // LITETOOLS_CORE_LOG_LOGGER_H
