#include "clipboard_repository.h"

#include "litetools/plugin/plugin_services.h"

#include <QDateTime>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <utility>

ClipboardRepository::ClipboardRepository(litetools::plugin::IStorage* storage,
                                         QString tableName)
    : m_storage(storage)
    , m_tableName(std::move(tableName))
{
}

bool ClipboardRepository::ensureSchema(QString* errorMessage)
{
    if (m_storage == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("宿主存储不可用。");
        }
        return false;
    }

    const QString sql = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS %1 ("
        "  id         INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  text       TEXT    NOT NULL,"
        "  hash       TEXT    NOT NULL,"
        "  pinned     INTEGER NOT NULL DEFAULT 0,"
        "  created_at INTEGER NOT NULL"
        ")").arg(m_tableName);

    return m_storage->execute(sql, QVariantList(), errorMessage);
}

bool ClipboardRepository::insertText(const QString& text,
                                     const QString& hash,
                                     QString* errorMessage)
{
    if (m_storage == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("宿主存储不可用。");
        }
        return false;
    }

    const QString sql = QStringLiteral(
        "INSERT INTO %1 (text, hash, pinned, created_at) VALUES (?, ?, 0, ?)")
                            .arg(m_tableName);

    const QVariantList binds = {
        text,
        hash,
        static_cast<qlonglong>(QDateTime::currentSecsSinceEpoch()),
    };
    return m_storage->execute(sql, binds, errorMessage);
}

QList<ClipboardEntry> ClipboardRepository::entries(const QString& search, int limit) const
{
    QList<ClipboardEntry> result;
    if (m_storage == nullptr) {
        return result;
    }

    QString sql = QStringLiteral(
        "SELECT id, text, pinned, created_at FROM %1").arg(m_tableName);
    QVariantList binds;

    const QString trimmed = search.trimmed();
    if (!trimmed.isEmpty()) {
        sql += QStringLiteral(" WHERE text LIKE ?");
        binds.append(QStringLiteral("%") + trimmed + QStringLiteral("%"));
    }

    sql += QStringLiteral(" ORDER BY pinned DESC, created_at DESC, id DESC LIMIT ?");
    binds.append(limit);

    QString error;
    const QList<QVariantMap> rows = m_storage->query(sql, binds, &error);

    result.reserve(rows.size());
    for (const QVariantMap& row : rows) {
        ClipboardEntry entry;
        entry.id = row.value(QStringLiteral("id")).toLongLong();
        entry.text = row.value(QStringLiteral("text")).toString();
        entry.pinned = row.value(QStringLiteral("pinned")).toInt() != 0;
        entry.createdAt = row.value(QStringLiteral("created_at")).toLongLong();
        result.append(entry);
    }
    return result;
}

QString ClipboardRepository::textById(qint64 id) const
{
    if (m_storage == nullptr) {
        return QString();
    }

    const QString sql = QStringLiteral("SELECT text FROM %1 WHERE id = ?").arg(m_tableName);
    QString error;
    const QList<QVariantMap> rows = m_storage->query(sql, {id}, &error);
    if (rows.isEmpty()) {
        return QString();
    }
    return rows.first().value(QStringLiteral("text")).toString();
}

bool ClipboardRepository::setPinned(qint64 id, bool pinned)
{
    if (m_storage == nullptr) {
        return false;
    }
    const QString sql = QStringLiteral("UPDATE %1 SET pinned = ? WHERE id = ?").arg(m_tableName);
    return m_storage->execute(sql, {pinned ? 1 : 0, id});
}

bool ClipboardRepository::remove(qint64 id)
{
    if (m_storage == nullptr) {
        return false;
    }
    const QString sql = QStringLiteral("DELETE FROM %1 WHERE id = ?").arg(m_tableName);
    return m_storage->execute(sql, {id});
}

bool ClipboardRepository::clearAll()
{
    if (m_storage == nullptr) {
        return false;
    }
    const QString sql = QStringLiteral("DELETE FROM %1").arg(m_tableName);
    return m_storage->execute(sql, QVariantList());
}

bool ClipboardRepository::enforceLimit(int maxItems)
{
    if (m_storage == nullptr || maxItems <= 0) {
        return true;
    }

    // 保留最近的 maxItems 条未置顶记录；置顶记录不受上限影响
    const QString sql = QStringLiteral(
        "DELETE FROM %1 WHERE pinned = 0 AND id NOT IN ("
        "  SELECT id FROM %1 WHERE pinned = 0 ORDER BY created_at DESC, id DESC LIMIT ?"
        ")").arg(m_tableName);

    return m_storage->execute(sql, {maxItems});
}

int ClipboardRepository::count() const
{
    if (m_storage == nullptr) {
        return 0;
    }

    const QString sql = QStringLiteral("SELECT COUNT(*) AS total FROM %1").arg(m_tableName);
    QString error;
    const QList<QVariantMap> rows = m_storage->query(sql, {}, &error);
    if (rows.isEmpty()) {
        return 0;
    }
    return rows.first().value(QStringLiteral("total")).toInt();
}
