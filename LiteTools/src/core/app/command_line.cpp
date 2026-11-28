#include "app/command_line.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QStringList>

namespace litetools {

bool parseCommandLine(CommandLineOptions* options, QString* errorMessage)
{
    if (options == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("内部错误：命令行解析结果指针为空。");
        }
        return false;
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("LiteTools —— 跨平台通用桌面工具集合"));
    const QCommandLineOption helpOption = parser.addHelpOption();
    const QCommandLineOption versionOption = parser.addVersionOption();

    const QCommandLineOption verboseOption(
        QStringLiteral("verbose"),
        QStringLiteral("输出调试级别的日志"));
    const QCommandLineOption portableOption(
        QStringLiteral("portable"),
        QStringLiteral("便携模式：数据与日志放在可执行文件旁的 data/ 目录"));
    const QCommandLineOption resetConfigOption(
        QStringLiteral("reset-config"),
        QStringLiteral("启动前清空本地设置（插件启用状态等不受影响）"));
    const QCommandLineOption dataDirOption(
        QStringLiteral("data-dir"),
        QStringLiteral("覆盖数据目录（测试用）"),
        QStringLiteral("path"));

    const QCommandLineOption themeOption(
        QStringLiteral("theme"),
        QStringLiteral("设置主题：light / dark / system（会写入本地设置）"),
        QStringLiteral("mode"));

    const QCommandLineOption listPluginsOption(
        QStringLiteral("list-plugins"),
        QStringLiteral("列出插件及其状态后退出（不显示窗口）"));
    const QCommandLineOption disablePluginOption(
        QStringLiteral("disable-plugin"),
        QStringLiteral("禁用指定插件（可重复），状态写入本地数据库"),
        QStringLiteral("id"));
    const QCommandLineOption enablePluginOption(
        QStringLiteral("enable-plugin"),
        QStringLiteral("启用指定插件（可重复），状态写入本地数据库"),
        QStringLiteral("id"));

    // 内部选项：桌面环境把全局快捷键映射成命令后，用 owner id 唤醒主进程。
    // 普通用户不需要直接使用；日志中的 "owner=..." 就是它的值。
    const QCommandLineOption invokeShortcutOption(
        QStringLiteral("invoke-shortcut"),
        QStringLiteral("内部使用：按 owner id 触发已注册的全局快捷键"),
        QStringLiteral("owner"));

    parser.addOption(verboseOption);
    parser.addOption(portableOption);
    parser.addOption(resetConfigOption);
    parser.addOption(dataDirOption);
    parser.addOption(themeOption);
    parser.addOption(listPluginsOption);
    parser.addOption(disablePluginOption);
    parser.addOption(enablePluginOption);
    parser.addOption(invokeShortcutOption);

    if (!parser.parse(QCoreApplication::arguments())) {
        if (errorMessage != nullptr) {
            *errorMessage = parser.errorText();
        }
        return false;
    }

    // 这两个分支会打印并退出进程，属于命令行工具的标准行为
    if (parser.isSet(helpOption)) {
        parser.showHelp(0);
    }
    if (parser.isSet(versionOption)) {
        parser.showVersion();
    }

    options->verbose = parser.isSet(verboseOption);
    options->portable = parser.isSet(portableOption);
    options->resetConfig = parser.isSet(resetConfigOption);
    options->dataDir = parser.value(dataDirOption);
    options->theme = parser.value(themeOption);

    options->listPlugins = parser.isSet(listPluginsOption);
    options->disablePlugins = parser.values(disablePluginOption);
    options->enablePlugins = parser.values(enablePluginOption);

    if (parser.isSet(invokeShortcutOption)) {
        bool ok = false;
        const int owner = parser.value(invokeShortcutOption).toInt(&ok);
        if (!ok || owner <= 0) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("--invoke-shortcut 需要一个正整数 owner id。");
            }
            return false;
        }
        options->invokeShortcutOwner = owner;
    }

    return true;
}

} // namespace litetools
