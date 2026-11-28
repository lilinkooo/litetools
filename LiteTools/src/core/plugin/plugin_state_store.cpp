#include "plugin/plugin_state_store.h"

#include "db/database.h"
#include "log/logger.h"

#include <QDateTime>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace litetools {
namespace {

const QString kLogCategory = QStringLiteral("lt.plugin.state");

} // namespace

PluginStateStore::PluginStateStore(Database* database)
    : m_database(database)
{
    load();
}

bool PluginStateStore::isPersistent() const
{
    return (m_database != nullptr) && m_database->isOpen();
}

bool PluginStateStore::isEnabled(const QString& pluginId, bool defaultValue) const
{
    const auto it = m_states.constFind(pluginId);
    return (it == m_states.constEnd()) ? defaultValue : it->enabled;
}

void PluginStateStore::setEnabled(const QString& pluginId, bool enabled, const QString& version)
{
    if (pluginId.isEmpty()) {
        return;
    }

    State& state = m_states[pluginId];
    state.enabled = enabled;
    if (!version.isEmpty()) {
        state.version = version;
    }

    if (!isPersistent()) {
        return;
    }

    // 先尝试更新；没有记录再插入。避免依赖 UPSERT 语法（旧发行版的 SQLite 可能不支持）。
    QSqlQuery update(m_database->connection());
    update.prepare(QStringLiteral(
        "UPDATE plugin_state SET enabled = ?, "
        "version = COALESCE(NULLIF(?, ''), version), updated_at = ? WHERE plugin_id = ?"));
    update.addBindValue(enabled ? 1 : 0);
    update.addBindValue(version);
    update.addBindValue(QDateTime::currentSecsSinceEpoch());
    update.addBindValue(pluginId);

    if (!update.exec()) {
        logWarn(kLogCategory,
                QStringLiteral("更新插件状态失败（%1）：%2")
                    .arg(pluginId, update.lastError().text()));
        return;
    }
    if (update.numRowsAffected() > 0) {
        return;
    }

    QSqlQuery insert(m_database->connection());
    insert.prepare(QStringLiteral(
        "INSERT INTO plugin_state(plugin_id, enabled, version, updated_at) "
        "VALUES(?, ?, ?, ?)"));
    insert.addBindValue(pluginId);
    insert.addBindValue(enabled ? 1 : 0);
    insert.addBindValue(version);
    insert.addBindValue(QDateTime::currentSecsSinceEpoch());

    if (!insert.exec()) {
        logWarn(kLogCategory,
                QStringLiteral("插入插件状态失败（%1）：%2")
                    .arg(pluginId, insert.lastError().text()));
    }
}

void PluginStateStore::setLastError(const QString& pluginId, const QString& error)
{
    if (pluginId.isEmpty()) {
        return;
    }
    m_states[pluginId].lastError = error;

    if (!isPersistent()) {
        return;
    }

    QSqlQuery update(m_database->connection());
    update.prepare(QStringLiteral(
        "UPDATE plugin_state SET last_error = ?, updated_at = ? WHERE plugin_id = ?"));
    update.addBindValue(error);
    update.addBindValue(QDateTime::currentSecsSinceEpoch());
    update.addBindValue(pluginId);

    if (!update.exec()) {
        return;
    }
    if (update.numRowsAffected() > 0) {
        return;
    }

    QSqlQuery insert(m_database->connection());
    insert.prepare(QStringLiteral(
        "INSERT INTO plugin_state(plugin_id, enabled, last_error, updated_at) "
        "VALUES(?, 1, ?, ?)"));
    insert.addBindValue(pluginId);
    insert.addBindValue(error);
    insert.addBindValue(QDateTime::currentSecsSinceEpoch());
    insert.exec();
}

QString PluginStateStore::lastError(const QString& pluginId) const
{
    const auto it = m_states.constFind(pluginId);
    return (it == m_states.constEnd()) ? QString() : it->lastError;
}

void PluginStateStore::load()
{
    m_states.clear();
    if (!isPersistent()) {
        return;
    }

    QSqlQuery query(m_database->connection());
    if (!query.exec(QStringLiteral(
            "SELECT plugin_id, enabled, version, last_error FROM plugin_state"))) {
        logWarn(kLogCategory,
                QStringLiteral("读取插件状态失败：%1").arg(query.lastError().text()));
        return;
    }

    while (query.next()) {
        State state;
        state.enabled = query.value(1).toInt() != 0;
        state.version = query.value(2).toString();
        state.lastError = query.value(3).toString();
        m_states.insert(query.value(0).toString(), state);
    }
}

} // namespace litetools
