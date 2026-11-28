#ifndef LITETOOLS_CLIPBOARD_PAGE_HOST_H
#define LITETOOLS_CLIPBOARD_PAGE_HOST_H

#include <QKeySequence>

#include "clipboard_repository.h"

/*!
    \brief 页面/面板访问插件能力的窄接口（由 ClipboardPlugin 实现）。

    UI 只知道自己需要"查列表 / 复制 / 置顶 / 删除 / 设置"，
    不直接依赖插件类；这样页面与快速面板都能独立复用同一份数据能力。
*/
class ClipboardPageHost
{
public:
    virtual ~ClipboardPageHost() = default;

    /*!
        \brief 按置顶、时间倒序查询。

        \param limit 最多返回多少条；<= 0 表示使用插件配置的上限
    */
    virtual QList<ClipboardEntry> entries(const QString& search, int limit = 0) const = 0;

    virtual void copyEntry(qint64 id) = 0;
    virtual void setPinned(qint64 id, bool pinned) = 0;
    virtual void removeEntry(qint64 id) = 0;
    virtual void clearAll() = 0;

    virtual int maxItems() const = 0;
    virtual void setMaxItems(int value) = 0;
    virtual bool ignoreDuplicates() const = 0;
    virtual void setIgnoreDuplicates(bool ignore) = 0;
    virtual bool monitoring() const = 0;
    virtual void setMonitoring(bool enabled) = 0;

    // ---- 唤出快捷键（设置页用）

    //! 当前唤出快捷键；空表示禁用
    virtual QKeySequence panelHotkey() const = 0;

    /*!
        \brief 修改唤出快捷键并立即生效；空序列表示禁用。

        注册失败时会回滚到修改前的快捷键，并通过 hotkeyStatus() 暴露原因。
    */
    virtual bool setPanelHotkey(const QKeySequence& sequence) = 0;

    //! 编辑快捷键期间暂停注册，避免"按一次旧快捷键就把面板弹出来"
    virtual void setHotkeySuspended(bool suspended) = 0;

    //! 人类可读状态：已注册 / 未设置 / 不支持 / 注册失败原因
    virtual QString hotkeyStatus() const = 0;

    //! 当前平台是否支持全局快捷键
    virtual bool hotkeySupported() const = 0;

    //! 直接打开快速面板（不依赖全局快捷键，Wayland 下也可用）
    virtual void showQuickPanel() = 0;
};

#endif // LITETOOLS_CLIPBOARD_PAGE_HOST_H
