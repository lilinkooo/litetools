#ifndef LITETOOLS_FILESEARCH_TYPES_H
#define LITETOOLS_FILESEARCH_TYPES_H

#include <QFileInfo>
#include <QList>
#include <QMetaType>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QtGlobal>

/*!
    \brief 一次检索的条件。

    无索引直接遍历：这里只描述"从哪里开始、按什么过滤"，
    不含任何与 UI 相关的状态。
*/
struct FileSearchQuery
{
    //! 搜索起点目录（可多个；相对路径在页面层就已被规范化为绝对路径）
    QStringList rootPaths;

    //! 关键字；为空表示不按名称过滤（配合类型/扩展名做"浏览式"列举）
    QString keyword;

    bool matchCase = false;
    bool includeFiles = true;
    bool includeDirs = true;
    bool includeHidden = false;

    //! 命中上限：达到后主动停止并标记 truncated，避免一次搜索吃掉几百 MB
    int maxResults = 2000;

    //! 最大深度；0 表示不限
    int maxDepth = 0;

    //! 扩展名白名单（不含点、小写）；为空表示不限。对文件夹不适用
    QStringList extensions;

    //! 排除的名称模式（node_modules / .git / *.tmp），目录命中时整棵子树跳过
    QStringList excludePatterns;

    bool isValid() const { return !rootPaths.isEmpty(); }
};

//! 一条检索结果
struct FileSearchHit
{
    QString path;
    QString name;
    bool isDir = false;
    qint64 size = 0;
    qint64 modifiedAt = 0; //!< 秒级时间戳
};

Q_DECLARE_METATYPE(FileSearchHit)
Q_DECLARE_METATYPE(QList<FileSearchHit>)

namespace filesearch {

//! 过滤出真实存在的目录，并去重（按传入顺序）
inline QStringList existingDirectories(const QStringList& candidates)
{
    QStringList result;
    for (const QString& path : candidates) {
        const QString trimmed = path.trimmed();
        if (trimmed.isEmpty() || result.contains(trimmed)) {
            continue;
        }

        const QFileInfo info(trimmed);
        if (info.exists() && info.isDir()) {
            result.append(trimmed);
        }
    }
    return result;
}

//! 拆分用户输入的列表（; 、, 与换行都算分隔符），去空去重
inline QStringList splitPatterns(const QString& text)
{
    QStringList result;
    const QStringList parts =
        text.split(QRegularExpression(QStringLiteral("[;,\\n\\r]+")), Qt::SkipEmptyParts);

    for (const QString& part : parts) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty() && !result.contains(trimmed)) {
            result.append(trimmed);
        }
    }
    return result;
}

} // namespace filesearch

#endif // LITETOOLS_FILESEARCH_TYPES_H
