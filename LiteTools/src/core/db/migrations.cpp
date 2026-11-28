#include "db/migrations.h"

#include "db/database.h"

#include <QSqlQuery>
#include <QStringList>
#include <QVariant>

namespace litetools {
namespace db {
namespace {

/*!
    每个版本对应的 SQL 列表。

    约束：
      · 一律使用 IF NOT EXISTS，保证重复执行安全；
      · 不在迁移里做数据搬迁之外的花哨逻辑，保持可读、可回滚；
      · 不删除列（SQLite 删列代价高且易丢数据），只追加。
*/
QStringList statementsForVersion(int version)
{
    if (version == 1) {
        return {
            // 元信息：库版本、创建时间等
            QStringLiteral(
                "CREATE TABLE IF NOT EXISTS app_meta ("
                "  key   TEXT PRIMARY KEY,"
                "  value TEXT NOT NULL"
                ")"),
            // 应用设置：key/value，value 为带类型前缀的文本（见 SettingsStore）
            QStringLiteral(
                "CREATE TABLE IF NOT EXISTS settings ("
                "  key        TEXT PRIMARY KEY,"
                "  value      TEXT NOT NULL,"
                "  updated_at INTEGER NOT NULL"
                ")"),
            // 插件启用状态：插件 id 为主键，禁用后重启仍保持
            QStringLiteral(
                "CREATE TABLE IF NOT EXISTS plugin_state ("
                "  plugin_id  TEXT PRIMARY KEY,"
                "  enabled    INTEGER NOT NULL DEFAULT 1,"
                "  version    TEXT,"
                "  last_error TEXT,"
                "  updated_at INTEGER NOT NULL"
                ")"),
            // 插件私有 KV：避免每个插件单独建表，key 由插件自己命名空间化
            QStringLiteral(
                "CREATE TABLE IF NOT EXISTS plugin_kv ("
                "  plugin_id  TEXT NOT NULL,"
                "  key        TEXT NOT NULL,"
                "  value      TEXT NOT NULL,"
                "  updated_at INTEGER NOT NULL,"
                "  PRIMARY KEY (plugin_id, key)"
                ")"),
        };
    }
    return {};
}

//! 读取 PRAGMA user_version；失败返回 -1
int readUserVersion(Database& database, QString* errorMessage)
{
    QSqlQuery query = database.newQuery();
    if (!query.exec(QStringLiteral("PRAGMA user_version"))) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("读取数据库版本失败。");
        }
        return -1;
    }
    if (!query.next()) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("数据库版本查询没有返回结果。");
        }
        return -1;
    }
    return query.value(0).toInt();
}

} // namespace

bool applyMigrations(Database& database, QString* errorMessage)
{
    const int currentVersion = readUserVersion(database, errorMessage);
    if (currentVersion < 0) {
        return false;
    }

    if (currentVersion > kSchemaVersion) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("数据库版本（v%1）高于当前程序支持的版本（v%2），"
                                           "请升级 LiteTools 后再打开。")
                                .arg(currentVersion)
                                .arg(kSchemaVersion);
        }
        return false;
    }

    if (currentVersion == kSchemaVersion) {
        return true;
    }

    QString execError;
    if (!database.exec(QStringLiteral("BEGIN IMMEDIATE"), &execError)) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("无法开启迁移事务：%1").arg(execError);
        }
        return false;
    }

    for (int version = currentVersion + 1; version <= kSchemaVersion; ++version) {
        const QStringList statements = statementsForVersion(version);
        if (statements.isEmpty()) {
            database.exec(QStringLiteral("ROLLBACK"), nullptr);
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("缺少 v%1 的迁移定义。").arg(version);
            }
            return false;
        }

        for (const QString& sql : statements) {
            QString statementError;
            if (!database.exec(sql, &statementError)) {
                database.exec(QStringLiteral("ROLLBACK"), nullptr);
                if (errorMessage != nullptr) {
                    *errorMessage = QStringLiteral("执行 v%1 迁移失败：%2")
                                        .arg(version)
                                        .arg(statementError);
                }
                return false;
            }
        }
    }

    if (!database.exec(QStringLiteral("PRAGMA user_version = %1").arg(kSchemaVersion), &execError)) {
        database.exec(QStringLiteral("ROLLBACK"), nullptr);
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("写入数据库版本失败：%1").arg(execError);
        }
        return false;
    }

    if (!database.exec(QStringLiteral("COMMIT"), &execError)) {
        database.exec(QStringLiteral("ROLLBACK"), nullptr);
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("提交迁移事务失败：%1").arg(execError);
        }
        return false;
    }

    // 首次创建时记录建库时间；失败不致命
    QSqlQuery metaQuery = database.newQuery();
    metaQuery.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO app_meta(key, value) VALUES('created_at', datetime('now'))"));
    metaQuery.exec();

    return true;
}

} // namespace db
} // namespace litetools
