#include "paths/app_paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QtGlobal>

namespace litetools {
namespace {

//! 非便携模式下的数据目录（依赖 QCoreApplication 的 org/app 名，必须先设元信息）
QString defaultDataDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

/*!
    非便携模式下的日志目录。

    日志与配置分开是刻意的：Windows 上 %APPDATA% 会漫游，日志不适合跟着走；
    Linux 上 ~/.local/state 是日志的正确归属（XDG Base Directory 规范）。
    Qt 5.14 没有通用的 StateLocation 枚举，因此这里按平台取环境变量。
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

} // namespace

AppPaths AppPaths::resolve(bool portable, const QString& dataDirOverride)
{
    AppPaths paths;
    paths.m_appDir = QCoreApplication::applicationDirPath();

    const bool markerPresent = QFileInfo(
        QDir(paths.m_appDir).filePath(QStringLiteral("portable.marker"))).exists();
    paths.m_portable = portable || markerPresent;

    if (!dataDirOverride.isEmpty()) {
        // 显式覆盖优先，且不再宣称便携模式（覆盖通常是测试或特殊部署）
        paths.m_dataDir = QDir::cleanPath(dataDirOverride);
        paths.m_portable = false;
    } else if (paths.m_portable) {
        paths.m_dataDir = QDir(paths.m_appDir).filePath(QStringLiteral("data"));
    } else {
        paths.m_dataDir = defaultDataDir();
    }

    if (paths.m_portable || !dataDirOverride.isEmpty()) {
        paths.m_logDir = QDir(paths.m_dataDir).filePath(QStringLiteral("logs"));
    } else {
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
    return true;
}

} // namespace litetools
