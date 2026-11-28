#ifndef LITETOOLS_FILESEARCH_HOST_H
#define LITETOOLS_FILESEARCH_HOST_H

#include <QKeySequence>
#include <QString>

#include "filesearch_preferences.h"

/*!
    \brief 页面/面板访问插件能力的窄接口（由 FileSearchPlugin 实现）。

    与剪贴板插件的 ClipboardPageHost 同一思路：UI 不直接依赖插件类。
    插件在这层背后负责：设置的持久化、最近范围维护、全局快捷键注册。
*/
class FileSearchHost
{
public:
    virtual ~FileSearchHost() = default;

    //! 当前全部设置（含插件维护的最近范围）
    virtual FileSearchPreferences preferences() const = 0;

    /*!
        \brief 保存设置并持久化。

        插件会做规范化（去重、裁剪上限），并在内部合并最近使用范围；
        页面下次读取 preferences() 即可看到更新后的历史。
    */
    virtual void setPreferences(const FileSearchPreferences& prefs) = 0;

    /*!
        \brief 清空最近使用范围。

        单独一个方法而不是"传个空的 recentRoots 进去"：setPreferences 会把
        本次范围自动并入历史，用它清空就会立刻被加回来。
    */
    virtual void clearRecentRoots() = 0;

    //! 页面按钮 → 打开快速面板（不依赖全局快捷键）
    virtual void showQuickPanel() = 0;

    /*!
        \brief 把一次搜索的汇总写进插件日志（性能观测点）。

        用户看不到日志，但排查"为什么某次搜索慢"时，
        扫描数/命中数/耗时是唯一可回溯的客观数据。
    */
    virtual void logSearchSummary(int scanned, int matched, qint64 elapsedMs) = 0;

    // ---- 全局快捷键

    virtual QKeySequence panelHotkey() const = 0;

    //! 修改快捷键；注册失败时回滚并返回 false（原因见 hotkeyStatus()）
    virtual bool setPanelHotkey(const QKeySequence& sequence) = 0;

    //! 录制期间暂停注册，避免按下旧组合时面板被弹出
    virtual void setHotkeySuspended(bool suspended) = 0;

    virtual bool hotkeySupported() const = 0;

    //! 人类可读状态：已注册 / 未设置 / 不支持 / 失败原因
    virtual QString hotkeyStatus() const = 0;
};

#endif // LITETOOLS_FILESEARCH_HOST_H
