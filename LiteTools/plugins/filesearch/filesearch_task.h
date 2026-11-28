#ifndef LITETOOLS_FILESEARCH_TASK_H
#define LITETOOLS_FILESEARCH_TASK_H

#include <QThread>

#include <atomic>

#include "filesearch_types.h"

/*!
    \brief 一次目录遍历任务（独立线程执行）。

    无索引直接检索：从 rootPaths 中的每个目录开始按层遍历，每层用一个
    QDirIterator 枚举，命中即批量回传。取消靠原子标志，遍历途中随时可停。

    安全边界（避免"搜一次卡死或吃爆内存"）：

      · 符号链接目录与 Windows reparse point（junction）一律不进入，
        否则 AppData 之类的目录环会让遍历永不结束；
      · 命中数到达上限立即停止并标记 truncated；
      · 无权限目录由 QDirIterator 静默跳过，不中断整体检索；
      · 结果按批（128 条）回传，避免跨线程信号频率过高。

    \note 所有信号都带 searchId：页面据此丢弃上一次检索的迟到批次。
*/
class FileSearchTask : public QThread
{
    Q_OBJECT

public:
    FileSearchTask(quint64 searchId, const FileSearchQuery& query, QObject* parent = nullptr);
    ~FileSearchTask() override;

    //! 请求终止；线程在下一个检查点退出
    void requestCancel() { m_cancel.store(true); }

signals:
    void batchReady(quint64 searchId, const QList<FileSearchHit>& hits);
    void progressChanged(quint64 searchId, int scanned, int matched, qint64 elapsedMs);
    void searchFinished(quint64 searchId,
                        bool canceled,
                        bool truncated,
                        int scanned,
                        int matched,
                        qint64 elapsedMs);

protected:
    void run() override;

private:
    quint64 m_searchId = 0;
    FileSearchQuery m_query;
    std::atomic<bool> m_cancel{ false };
};

#endif // LITETOOLS_FILESEARCH_TASK_H
