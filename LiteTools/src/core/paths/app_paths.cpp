#include "paths/app_paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStringList>
#include <QtGlobal>

namespace litetools {
namespace {

//! 平台标准目录（仅在程序目录不可写时作为回退）
QString defaultDataDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

/*!
    平台标准日志目录。

    Windows 上 %APPDATA% 会漫游，日志不适合跟着走，因此用 %LOCALAPPDATA%；
    Linux 按 XDG 规范用 ~/.local/state。
*/
QString defaultLogDir()
{
#ifdef Q_OS_WIN
    const QString localAppData = qEnvironmentVariable("LOCALAPPDATA");
    if (!localAppData.isEmpty()) {
        return QDir(localAppData).filePath(QStringLiteral("LiteTools/logs"));
    }
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
        .filePath(QStringLiteral("logs"));
#else
    const QString stateHome = qEnvironmentVariable("XDG_STATE_HOME");
    if (!stateHome.isEmpty()) {
        return QDir(stateHome).filePath(QStringLiteral("LiteTools/logs"));
    }
    return QDir(QDir::homePath()).filePath(QStringLiteral(".local/state/LiteTools/logs"));
#endif
}

/*!
    目录是否可写。

    不能只看 QFileInfo::isWritable()：Windows 上 ACL 与实际创建文件的行为可能不一致
    （尤其 Program Files）。这里直接创建并删除一个探针文件，结论最可靠。
*/
bool canWriteTo(const QString& directory)
{
    if (directory.isEmpty()) {
        return false;
    }
    if (!QDir().mkpath(directory)) {
        return false;
    }

    QFile probe(QDir(directory).filePath(QStringLiteral(".litetools-write-test")));
    if (!probe.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    probe.write("ok");
    probe.close();
    probe.remove();
    return true;
}

} // namespace

AppPaths AppPaths::resolve(bool portable, const QString& dataDirOverride)
{
    AppPaths paths;
    paths.m_appDir = QCoreApplication::applicationDirPath();

    // 显式覆盖优先：用于测试或特殊部署，不参与"是否回退"的判定
    if (!dataDirOverride.isEmpty()) {
        paths.m_dataDir = QDir::cleanPath(dataDirOverride);
        paths.m_logDir = QDir(paths.m_dataDir).filePath(QStringLiteral("logs"));
        paths.m_local = false;
        paths.m_portable = false;
        paths.m_fallback = false;
        paths.m_pluginsDir = QDir(paths.m_appDir).filePath(QStringLiteral("plugins"));
        paths.m_databasePath = QDir(paths.m_dataDir).filePath(QStringLiteral("litetools.db"));
        paths.m_lockPath = QDir(paths.m_dataDir).filePath(QStringLiteral("instance.lock"));
        return paths;
    }

    const bool markerPresent = QFileInfo(
        QDir(paths.m_appDir).filePath(QStringLiteral("portable.marker"))).exists();
    const bool localRequested = portable || markerPresent;
    const bool localWritable = canWriteTo(paths.m_appDir);

    if (localRequested || localWritable) {
        // 默认路径：数据与日志都放在程序目录
        paths.m_local = true;
        paths.m_portable = localRequested;
        paths.m_fallback = false;
        paths.m_dataDir = QDir(paths.m_appDir).filePath(QStringLiteral("data"));
        paths.m_logDir = QDir(paths.m_appDir).filePath(QStringLiteral("logs"));
    } else {
        // 程序目录不可写且用户没强制便携：回退到平台标准目录，稍后由 Application 告警
        paths.m_local = false;
        paths.m_portable = false;
        paths.m_fallback = true;
        paths.m_dataDir = defaultDataDir();
        paths.m_logDir = defaultLogDir();
    }

    paths.m_pluginsDir   = QDir(paths.m_appDir).filePath(QStringLiteral("plugins"));
    paths.m_databasePath = QDir(paths.m_dataDir).filePath(QStringLiteral("litetools.db"));
    paths.m_lockPath     = QDir(paths.m_dataDir).filePath(QStringLiteral("instance.lock"));
    return paths;
}

bool AppPaths::ensureDirectories(QString* errorMessage) const
{
    const QStringList directories = { m_dataDir, m_logDir, m_pluginsDir };
    for (const QString& directory : directories) {
        if (directory.isEmpty()) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("运行目录解析结果为空，无法继续。");
            }
            return false;
        }
        if (!QDir().mkpath(directory)) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("无法创建目录：%1")
                                    .arg(QDir::toNativeSeparators(directory));
            }
            return false;
        }
    }

    // 数据与日志必须真的可写；插件目录只读（如 Program Files）不影响运行
    if (!canWriteTo(m_dataDir)) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("数据目录不可写：%1（便携模式请换到可写目录，"
                                           "或去掉 --portable 让程序回退到用户目录）")
                                .arg(QDir::toNativeSeparators(m_dataDir));
        }
        return false;
    }
    if (!canWriteTo(m_logDir)) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("日志目录不可写：%1")
                                .arg(QDir::toNativeSeparators(m_logDir));
        }
        return false;
    }

    return true;
}

} // namespace litetools
