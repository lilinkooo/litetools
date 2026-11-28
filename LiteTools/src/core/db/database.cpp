#include "db/database.h"

#include <QDateTime>
#include <QFile>
#include <QSqlError>
#include <QStringList>
#include <QVariant>

namespace litetools {

Database::Database()
    : m_connectionName(QStringLiteral("litetools-%1")
                           .arg(QString::number(reinterpret_cast<quintptr>(this), 16)))
{
}

Database::~Database()
{
    tearDown();
}

bool Database::open(const QString& filePath,
                    QString* errorMessage,
                    bool* recreatedAfterCorruption)
{
    tearDown();
    m_filePath = filePath;

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("Qt SQLite 驱动（QSQLITE）不可用，请检查 Qt 安装是否包含 sqldrivers。");
        }
        return false;
    }

    if (!openInternal(errorMessage)) {
        return false;
    }

    QString checkError;
    if (!integrityCheck(&checkError)) {
        tearDown();

        const QString backupPath = QStringLiteral("%1.corrupt-%2")
                                       .arg(filePath,
                                            QDateTime::currentDateTime().toString(
                                                QStringLiteral("yyyyMMdd-HHmmss")));
        QFile::remove(backupPath);
        if (!QFile::rename(filePath, backupPath)) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("数据库损坏（%1），且无法备份原文件到 %2。")
                                    .arg(checkError, backupPath);
            }
            return false;
        }

        if (recreatedAfterCorruption != nullptr) {
            *recreatedAfterCorruption = true;
        }
        if (!openInternal(errorMessage)) {
            return false;
        }
    }

    // 连接级 PRAGMA：每次打开都要设置
    QString pragmaError;
    const QStringList pragmas = {
        QStringLiteral("PRAGMA journal_mode=WAL"),
        QStringLiteral("PRAGMA synchronous=NORMAL"),
        QStringLiteral("PRAGMA foreign_keys=ON"),
        QStringLiteral("PRAGMA busy_timeout=3000"),
    };
    for (const QString& pragma : pragmas) {
        if (!exec(pragma, &pragmaError)) {
            if (errorMessage != nullptr) {
                *errorMessage = QStringLiteral("设置数据库参数失败：%1").arg(pragmaError);
            }
            tearDown();
            return false;
        }
    }

    return true;
}

void Database::close()
{
    tearDown();
}

QSqlDatabase Database::connection() const
{
    return QSqlDatabase::database(m_connectionName, false);
}

QSqlQuery Database::newQuery() const
{
    return QSqlQuery(connection());
}

bool Database::exec(const QString& sql, QString* errorMessage)
{
    if (!m_open) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("数据库未打开，无法执行：%1").arg(sql);
        }
        return false;
    }

    QSqlQuery query(connection());
    if (query.exec(sql)) {
        return true;
    }

    if (errorMessage != nullptr) {
        *errorMessage = QStringLiteral("%1（SQL: %2）")
                            .arg(query.lastError().text(), sql);
    }
    return false;
}

bool Database::openInternal(QString* errorMessage)
{
    QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    database.setDatabaseName(m_filePath);
    database.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=3000"));

    if (!database.open()) {
        const QString message = database.lastError().text();
        database = QSqlDatabase();               // 先释放局部引用，再移除连接
        QSqlDatabase::removeDatabase(m_connectionName);
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("无法打开数据库 %1：%2")
                                .arg(m_filePath, message);
        }
        return false;
    }

    m_open = true;
    return true;
}

bool Database::integrityCheck(QString* errorMessage)
{
    QSqlQuery query(connection());
    if (!query.exec(QStringLiteral("PRAGMA quick_check"))) {
        if (errorMessage != nullptr) {
            *errorMessage = query.lastError().text();
        }
        return false;
    }

    if (!query.next()) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("完整性检查没有返回结果。");
        }
        return false;
    }

    const QString result = query.value(0).toString();
    if (result.compare(QStringLiteral("ok"), Qt::CaseInsensitive) != 0) {
        if (errorMessage != nullptr) {
            *errorMessage = result;
        }
        return false;
    }
    return true;
}

void Database::tearDown()
{
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase database = QSqlDatabase::database(m_connectionName, false);
            if (database.isOpen()) {
                database.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
    m_open = false;
}

} // namespace litetools
