#ifndef LITETOOLS_FILESEARCH_HOST_H
#define LITETOOLS_FILESEARCH_HOST_H

#include <QString>

/*!
    \brief 页面/面板访问插件能力的窄接口（由 FileSearchPlugin 实现）。

    与剪贴板插件的 ClipboardPageHost 同一思路：UI 不直接依赖插件类，
    插件只在这层背后维护搜索范围与快捷键状态。
*/
class FileSearchHost
{
public:
    virtual ~FileSearchHost() = default;

    //! 面板默认搜索根目录（页面最近一次使用的范围；为空表示未设置）
    virtual QString searchRoot() const = 0;

    //! 记录范围；页面每次发起搜索时调用，供快速面板复用
    virtual void setSearchRoot(const QString& root) = 0;

    //! 页面按钮 → 打开快速面板（不依赖全局快捷键）
    virtual void showQuickPanel() = 0;

    //! 全局快捷键状态的人类可读文本（只读展示）
    virtual QString hotkeyStatus() const = 0;
};

#endif // LITETOOLS_FILESEARCH_HOST_H
