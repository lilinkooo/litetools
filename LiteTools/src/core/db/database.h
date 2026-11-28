#ifndef LITETOOLS_CORE_DB_DATABASE_H
#define LITETOOLS_CORE_DB_DATABASE_H

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>

namespace litetools {

/*!
    \brief SQLite 连接封装（单连接、WAL、完整性检查、损坏自愈）。

    设计要点见 docs/adr/0003-storage-and-logging.md：

      · 全应用只持有一个连接，所有 SQL 经本类串行执行；
      · 打开时做 `PRAGMA quick_check`，损坏文件先备份为
        `litetools.db.corrupt-<时间戳>` 再重建，不让程序带着坏库运行；
      · 连接参数（WAL / NORMAL / foreign_keys / busy_timeout）每次打开都重设，
        这些是连接级设置，不会持久化到文件。

    \note 本类不做线程调度；调用方需保证在数据库所属线程执行 SQL。
          后续若需要后台读写，由宿主提供工作线程并在其中使用同一连接。
*/
class Database
{
public:
    Database();
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    /*!
        \brief 打开数据库并完成完整性检查与连接参数设置。

        \param filePath 数据库文件路径（目录需已存在）
        \param errorMessage 失败原因
        \param recreatedAfterCorruption 返回是否因损坏而重建（供上层提示用户）
    */
    bool open(const QString& filePath,
              QString* errorMessage,
              bool* recreatedAfterCorruption = nullptr);

    void close();
    bool isOpen() const { return m_open; }

    QString filePath() const { return m_filePath; }
    QSqlDatabase connection() const;
    QSqlQuery newQuery() const;

    //! 执行一条 SQL；失败时返回 false 并写回错误（含 SQL 文本，便于定位）
    bool exec(const QString& sql, QString* errorMessage);

private:
    bool openInternal(QString* errorMessage);
    bool integrityCheck(QString* errorMessage);
    void tearDown();

    QString m_filePath;
    QString m_connectionName;
    bool m_open = false;
};

} // namespace litetools

#endif // LITETOOLS_CORE_DB_DATABASE_H
