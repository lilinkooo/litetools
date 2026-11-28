#ifndef LITETOOLS_CORE_DB_MIGRATIONS_H
#define LITETOOLS_CORE_DB_MIGRATIONS_H

#include <QString>

namespace litetools {

class Database;

namespace db {

//! 当前程序期望的库结构版本（写入 `PRAGMA user_version`）
constexpr int kSchemaVersion = 1;

/*!
    \brief 按版本顺序执行迁移。

    规则（ADR-0003 §1.3）：
      · 一个版本内的语句要么全成功、要么整版回滚；
      · 库版本高于程序版本时拒绝启动（避免旧程序写坏新库）；
      · 全新库也真实地走一遍 v1 → vN 的迁移路径，写错会立刻暴露。

    \note 只加不删；未来新增字段时追加迁移步骤并提升 kSchemaVersion。
*/
bool applyMigrations(Database& database, QString* errorMessage);

} // namespace db
} // namespace litetools

#endif // LITETOOLS_CORE_DB_MIGRATIONS_H
