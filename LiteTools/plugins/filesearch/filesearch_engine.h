#ifndef LITETOOLS_FILESEARCH_ENGINE_H
#define LITETOOLS_FILESEARCH_ENGINE_H

#include <QObject>
#include <QString>

#include "filesearch_types.h"

class FileSearchTask;

/*!
    \brief 检索调度器：把 FileSearchTask 包成"一次一个"的可取消任务。

    页面只与本类交互：

        quint64 id = engine->start(query);
        engine->cancel();          // 用户点「停止」
        engine->cancelAndWait();   // 关闭页面/换新搜索前

    所有信号都带 searchId，接收方用它过滤掉上一次检索的迟到批次，
    避免"新搜索里混进旧结果"。

    \note 只在 GUI 线程使用；线程内部由 FileSearchTask 负责。
*/
class FileSearchEngine : public QObject
{
    Q_OBJECT

public:
    explicit FileSearchEngine(QObject* parent = nullptr);
    ~FileSearchEngine() override;

    /*!
        \brief 启动一次检索。

        若已有检索在跑，会先取消并等待其结束（最多 3 秒）。

        \return 本次检索 id；0 表示未能启动（原因写入 errorMessage）
    */
    quint64 start(const FileSearchQuery& query, QString* errorMessage = nullptr);

    //! 请求终止当前检索（异步，结果通过 searchFinished 汇报）
    void cancel();

    //! 请求终止并阻塞等待线程退出（页面销毁 / 插件 shutdown 用）
    void cancelAndWait(int timeoutMs = 3000);

    bool isRunning() const;

    //! 当前检索 id；未在检索时为 0
    quint64 currentId() const { return m_currentId; }

signals:
    void batchReady(quint64 searchId, const QList<FileSearchHit>& hits);
    void progressChanged(quint64 searchId, int scanned, int matched, qint64 elapsedMs);
    void searchFinished(quint64 searchId,
                        bool canceled,
                        bool truncated,
                        int scanned,
                        int matched,
                        qint64 elapsedMs);

private:
    void discardTask();

    FileSearchTask* m_task = nullptr;
    quint64 m_currentId = 0;
    quint64 m_nextId = 1;
};

#endif // LITETOOLS_FILESEARCH_ENGINE_H
