#ifndef LITETOOLS_CLIPBOARD_REPOSITORY_H
#define LITETOOLS_CLIPBOARD_REPOSITORY_H

#include <QList>
#include <QString>

#include <memory>

namespace litetools {
namespace plugin {
class IStorage;
}
} // namespace litetools

//! 一条剪贴板记录
struct ClipboardEntry
{
    qint64 id = 0;
    QString text;
    qint64 createdAt = 0;
    bool pinned = false;
};

/*!
    \brief 剪贴板历史的数据访问层。

    表由插件通过 IStorage::scopedTableName("items") 获得（宿主保证前缀隔离），
    所有 SQL 都走宿主唯一连接，因此只在 GUI 线程调用。

    设计取舍：
      · 只存文本，不存图片（图片以路径/缩略图入库需要额外清理策略，留待后续）；
      · 去重只与"上一条"比较（hash 相同则跳过），不做全库去重 ——
        全库去重会让用户无法保留两段相同文本的历史位置；
      · 超限清理只删未置顶的记录，置顶的永不自动删除。
*/
class ClipboardRepository
{
public:
    ClipboardRepository(litetools::plugin::IStorage* storage, QString tableName);

    bool ensureSchema(QString* errorMessage);

    bool insertText(const QString& text, const QString& hash, QString* errorMessage);

    //! 按置顶、时间倒序返回；search 为空表示不过滤
    QList<ClipboardEntry> entries(const QString& search, int limit) const;

    QString textById(qint64 id) const;

    bool setPinned(qint64 id, bool pinned);
    bool remove(qint64 id);
    bool clearAll();

    //! 删除超出上限的未置顶记录
    bool enforceLimit(int maxItems);

    int count() const;

private:
    litetools::plugin::IStorage* m_storage = nullptr;
    QString m_tableName;
};

#endif // LITETOOLS_CLIPBOARD_REPOSITORY_H
