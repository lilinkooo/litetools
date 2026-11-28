#ifndef LITETOOLS_CORE_APP_COMMAND_LINE_H
#define LITETOOLS_CORE_APP_COMMAND_LINE_H

#include <QString>
#include <QStringList>

namespace litetools {

/*!
    \brief 启动参数。

    只保留"影响初始化顺序"的开关；业务参数（如打开某个工具）在插件体系完成后再加。
    `--invoke-shortcut` 是例外：它是桌面快捷键桥回传 owner id 的内部通道。
*/
struct CommandLineOptions
{
    bool verbose = false;      //!< --verbose：日志降到 Debug
    bool portable = false;     //!< --portable：数据/日志放在可执行文件旁
    bool resetConfig = false;  //!< --reset-config：启动时清空本地设置
    QString dataDir;           //!< --data-dir <path>：覆盖数据目录（测试用）
    QString theme;             //!< --theme <light|dark|system>：设置并持久化主题

    bool listPlugins = false;        //!< --list-plugins：列出插件后退出
    QStringList disablePlugins;      //!< --disable-plugin <id>（可重复）
    QStringList enablePlugins;       //!< --enable-plugin <id>（可重复）

    //! --invoke-shortcut <owner>：外部桌面快捷键桥调用，按 owner id 触发回调
    int invokeShortcutOwner = 0;
};

/*!
    \brief 解析命令行。

    `--help` / `--version` 会直接打印并退出进程（QCommandLineParser 的既定行为）。

    \return 解析失败返回 false，并把原因写入 errorMessage
*/
bool parseCommandLine(CommandLineOptions* options, QString* errorMessage);

} // namespace litetools

#endif // LITETOOLS_CORE_APP_COMMAND_LINE_H
