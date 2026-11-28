#include "log/logger.h"

#include <QByteArray>
#include <QDebug>
#include <QDir>
#include <QStringList>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <mutex>
#include <vector>

#include <spdlog/formatter.h>
#include <spdlog/sinks/base_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

namespace litetools {
namespace {

//! 单文件上限 5MB，保留 3 份滚动（与 ADR-0003 §2.2 一致）
constexpr std::size_t kMaxFileSize = 5 * 1024 * 1024;
constexpr std::size_t kMaxFiles = 3;

std::mutex g_mutex;
std::shared_ptr<spdlog::logger> g_logger;
bool g_installed = false;

#ifdef Q_OS_WIN
/*!
    \brief Windows 控制台 sink：把 UTF-8 文本转成本地代码页再输出。

    背景：日志内部一律 UTF-8（文件也是 UTF-8），但 Windows 控制台与
    Qt Creator 的"应用程序输出"面板都按系统 ANSI 代码页（简体中文下为 GBK）
    解码字节流。直接写 UTF-8 会显示成"鍚姩 LiteTools..."这类乱码。

    这里只影响控制台，文件 sink 仍写 UTF-8，方便用 VS Code 等工具查看。
    代价是 Windows 下没有 ANSI 颜色（Qt Creator 的输出面板本来也不解析颜色）。
*/
class LocalEncodingConsoleSink final : public spdlog::sinks::base_sink<std::mutex>
{
protected:
    void sink_it_(const spdlog::details::log_msg& msg) override
    {
        spdlog::memory_buf_t formatted;
        this->formatter_->format(msg, formatted);

        const QByteArray utf8(formatted.data(), static_cast<int>(formatted.size()));
        const QByteArray local = QString::fromUtf8(utf8).toLocal8Bit();
        std::fwrite(local.constData(), 1, static_cast<std::size_t>(local.size()), stdout);
    }

    void flush_() override
    {
        std::fflush(stdout);
    }
};
#endif // Q_OS_WIN

spdlog::level::level_enum toSpdlogLevel(LogLevel level)
{
    switch (level) {
    case LogLevel::Trace:    return spdlog::level::trace;
    case LogLevel::Debug:    return spdlog::level::debug;
    case LogLevel::Info:     return spdlog::level::info;
    case LogLevel::Warn:     return spdlog::level::warn;
    case LogLevel::Error:    return spdlog::level::err;
    case LogLevel::Critical: return spdlog::level::critical;
    }
    return spdlog::level::info;
}

LogLevel fromQtMsgType(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:    return LogLevel::Debug;
    case QtInfoMsg:     return LogLevel::Info;
    case QtWarningMsg:  return LogLevel::Warn;
    case QtCriticalMsg: return LogLevel::Error;
    case QtFatalMsg:    return LogLevel::Critical;
    }
    return LogLevel::Info;
}

/*!
    统一的落盘入口。

    格式串必须写成字面量：spdlog 1.x 的格式化接口在编译期校验格式串，
    把运行期字符串当格式串会编译失败或产生未定义行为。
*/
void writeThrough(LogLevel level, const QString& category, const QString& message)
{
    if (!g_logger) {
        // 日志尚未安装（或已关闭）时的兜底输出，不能走 qDebug 以免递归。
        // 控制台按本地代码页解码，所以这里同样转成本地编码。
        std::fprintf(stderr, "[%s] %s\n",
                     category.toLocal8Bit().constData(),
                     message.toLocal8Bit().constData());
        return;
    }
    g_logger->log(toSpdlogLevel(level), "[{}] {}",
                  category.toStdString(), message.toStdString());
}

//! Qt 消息处理器：把 qDebug/qWarning 等并入同一个日志出口
void qtMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    const QString category = (context.category != nullptr)
                                 ? QString::fromUtf8(context.category)
                                 : QStringLiteral("qt");
    writeThrough(fromQtMsgType(type), category, message);

    if (type == QtFatalMsg) {
        if (g_logger) {
            g_logger->flush();
        }
        std::abort();
    }
}

} // namespace

bool installLogger(const QString& logDir, LogLevel minLevel, QString* errorMessage)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_installed) {
        return true;
    }

    std::vector<spdlog::sink_ptr> sinks;
    QStringList problems;

    const QString logFile = QDir(logDir).filePath(QStringLiteral("litetools.log"));
    try {
        auto fileSink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
            logFile.toStdString(), kMaxFileSize, kMaxFiles);
        fileSink->set_level(spdlog::level::trace);
        sinks.push_back(fileSink);
    } catch (const std::exception& ex) {
        problems << QStringLiteral("文件日志不可用：%1").arg(QString::fromUtf8(ex.what()));
    } catch (...) {
        problems << QStringLiteral("文件日志不可用：未知错误");
    }

    try {
#ifdef Q_OS_WIN
        auto consoleSink = std::make_shared<LocalEncodingConsoleSink>();
#else
        auto consoleSink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
#endif
        consoleSink->set_level(spdlog::level::trace);
        sinks.push_back(consoleSink);
    } catch (...) {
        problems << QStringLiteral("控制台日志不可用");
    }

    if (sinks.empty()) {
        if (errorMessage != nullptr) {
            *errorMessage = problems.join(QStringLiteral("；"));
        }
        return false;
    }

    try {
        auto logger = std::make_shared<spdlog::logger>("litetools", sinks.begin(), sinks.end());
        logger->set_level(toSpdlogLevel(minLevel));
        logger->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] [t%t] %v");
        logger->flush_on(spdlog::level::warn);
        // 不启用周期性 flush（spdlog::logger 没有该成员，且会额外起定时线程）：
        // 依靠 warn 级自动 flush + 关键节点与退出时的显式 flush()。

        spdlog::set_default_logger(logger);
        g_logger = logger;
        g_installed = true;
        qInstallMessageHandler(qtMessageHandler);

        if (!problems.isEmpty()) {
            g_logger->warn("[lt.app] {}", problems.join(QStringLiteral("；")).toStdString());
        }
    } catch (const std::exception& ex) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("日志初始化失败：%1").arg(QString::fromUtf8(ex.what()));
        }
        g_logger.reset();
        g_installed = false;
        return false;
    }

    return true;
}

void shutdownLogger()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_installed) {
        return;
    }

    qInstallMessageHandler(nullptr);
    if (g_logger) {
        g_logger->flush();
    }
    spdlog::shutdown();
    g_logger.reset();
    g_installed = false;
}

void flushLogger()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_logger) {
        g_logger->flush();
    }
}

void logMessage(LogLevel level, const QString& category, const QString& message)
{
    writeThrough(level, category, message);
}

} // namespace litetools
