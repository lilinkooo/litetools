#ifndef LITETOOLS_CORE_PATHS_APP_PATHS_H
#define LITETOOLS_CORE_PATHS_APP_PATHS_H

#include <QString>

namespace litetools {

/*!
    \brief 应用运行期目录集合。

    默认策略：**数据与日志都放在程序所在目录**，便于便携使用与就地排查：

        <exe>/data/litetools.db      配置与业务数据
        <exe>/logs/litetools.log     日志
        <exe>/plugins/               插件

    两种例外：

      · `--data-dir <path>`：整体覆盖数据目录（日志随之为 `<path>/logs`）；
      · 程序目录不可写（例如装在 Program Files）：自动回退到平台标准目录
        （Windows `%APPDATA%` / `%LOCALAPPDATA%`，Linux XDG），并在日志里明确告警。
        若用户显式要求便携（`--portable` 或存在 `portable.marker`），则不回退，
        直接报错，避免"以为数据在旁边、其实写到了别处"。

    \note 所有路径在这里计算，真正创建由 ensureDirectories() 负责；
          其它模块不得自行拼接这些路径。
*/
class AppPaths
{
public:
    /*!
        \param portable        强制便携（程序目录），不允许回退
        \param dataDirOverride 非空时覆盖数据目录（测试用；日志进 `<dataDir>/logs`）
    */
    static AppPaths resolve(bool portable, const QString& dataDirOverride = QString());

    //! 创建数据 / 日志 / 插件目录，并验证数据与日志目录可写
    bool ensureDirectories(QString* errorMessage) const;

    QString appDir() const { return m_appDir; }
    QString dataDir() const { return m_dataDir; }
    QString logDir() const { return m_logDir; }
    QString pluginsDir() const { return m_pluginsDir; }
    QString databasePath() const { return m_databasePath; }
    QString instanceLockPath() const { return m_lockPath; }

    //! 用户显式要求便携（命令行或 marker）
    bool isPortable() const { return m_portable; }

    //! 数据与日志是否位于程序目录（默认即为 true）
    bool isLocalData() const { return m_local; }

    //! 是否因程序目录不可写而回退到平台标准目录
    bool usedFallback() const { return m_fallback; }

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
    bool m_local = true;
    bool m_fallback = false;
};

} // namespace litetools

#endif // LITETOOLS_CORE_PATHS_APP_PATHS_H
