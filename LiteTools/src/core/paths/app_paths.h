#ifndef LITETOOLS_CORE_PATHS_APP_PATHS_H
#define LITETOOLS_CORE_PATHS_APP_PATHS_H

#include <QString>

namespace litetools {

/*!
    \brief 应用运行期目录集合。

    路径规则见 docs/adr/0003-storage-and-logging.md §3：

      · Windows：数据 `%APPDATA%/LiteTools`，日志 `%LOCALAPPDATA%/LiteTools/logs`
      · Linux  ：数据 `~/.local/share/LiteTools`，日志 `~/.local/state/LiteTools/logs`
      · 便携模式：可执行文件旁存在 `portable.marker`（或命令行 `--portable`）时，
                 数据与日志都落在 `<exe>/data` 下。

    \note 目录只在这里计算，真正创建由 ensureDirectories() 负责；
          其它模块不得自行拼接这些路径。
*/
class AppPaths
{
public:
    /*!
        \param portable        命令行强制便携模式
        \param dataDirOverride 非空时覆盖数据目录（测试用；此时日志进 `<dataDir>/logs`）
    */
    static AppPaths resolve(bool portable, const QString& dataDirOverride = QString());

    //! 创建数据 / 日志 / 插件目录；失败时写回第一个失败路径
    bool ensureDirectories(QString* errorMessage) const;

    QString appDir() const { return m_appDir; }
    QString dataDir() const { return m_dataDir; }
    QString logDir() const { return m_logDir; }
    QString pluginsDir() const { return m_pluginsDir; }
    QString databasePath() const { return m_databasePath; }
    QString instanceLockPath() const { return m_lockPath; }
    bool isPortable() const { return m_portable; }

private:
    // 只允许通过 resolve() 构造，避免出现"半初始化"的路径对象
    AppPaths() = default;

    QString m_appDir;
    QString m_dataDir;
    QString m_logDir;
    QString m_pluginsDir;
    QString m_databasePath;
    QString m_lockPath;
    bool m_portable = false;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PATHS_APP_PATHS_H
