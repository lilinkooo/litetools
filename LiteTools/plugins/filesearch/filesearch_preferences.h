#ifndef LITETOOLS_FILESEARCH_PREFERENCES_H
#define LITETOOLS_FILESEARCH_PREFERENCES_H

#include <QString>
#include <QStringList>

/*!
    \brief 文件搜索的用户设置（持久化在 plugin_kv 的 `prefs/*` 键里）。

    由页面编辑、由插件读写；面板直接复用同一份设置，
    所以"页面上选好的范围与排除项"在快捷键面板里也立即生效。
*/
struct FileSearchPreferences
{
    //! 搜索范围（可多个；空表示未设置，页面会退回用户主目录）
    QStringList roots;

    //! 最近搜索过的单个范围，最近的在最前（由插件自动维护）
    QStringList recentRoots;

    //! 排除的名称模式：纯名称按完整匹配，含 * ? 按通配符匹配
    QStringList excludes;

    bool includeHidden = false;
    bool matchCase = false;

    //! 0=文件与文件夹 1=仅文件 2=仅文件夹
    int typeFilter = 0;

    //! 扩展名白名单原文（如 "png;jpg"）
    QString extensions;

    int maxResults = 2000;

    static constexpr int kMaxRecentRoots = 8;
    static constexpr int kMinResults = 100;
    static constexpr int kMaxResults = 50000;
};

#endif // LITETOOLS_FILESEARCH_PREFERENCES_H
