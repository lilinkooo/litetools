#include "filesearch_engine.h"

#include "filesearch_task.h"

#include <QDir>
#include <QFileInfo>

FileSearchEngine::FileSearchEngine(QObject* parent)
    : QObject(parent)
{
    // 跨线程信号传值需要注册；QList<FileSearchHit> 的内部元素已在头文件声明
    qRegisterMetaType<QList<FileSearchHit>>("QList<FileSearchHit>");
}

FileSearchEngine::~FileSearchEngine()
{
    cancelAndWait();
}

quint64 FileSearchEngine::start(const FileSearchQuery& query, QString* errorMessage)
{
    const auto fail = [errorMessage](const QString& reason) -> quint64 {
        if (errorMessage != nullptr) {
            *errorMessage = reason;
        }
        return 0;
    };

    if (!query.isValid()) {
        return fail(QStringLiteral("搜索范围为空。"));
    }

    // 允许部分根目录失效（例如移动硬盘没插），只要还有一个可用就继续
    const QStringList roots = filesearch::existingDirectories(query.rootPaths);
    if (roots.isEmpty()) {
        return fail(QStringLiteral("搜索范围不存在：%1")
                        .arg(query.rootPaths.join(QStringLiteral("; "))));
    }

    // 上一次检索可能还在跑：先停掉，避免两批结果混在一起
    cancelAndWait();

    m_currentId = m_nextId++;

    FileSearchQuery effective = query;
    effective.rootPaths = roots;

    m_task = new FileSearchTask(m_currentId, effective, this);
    connect(m_task, &FileSearchTask::batchReady,
            this, &FileSearchEngine::batchReady);
    connect(m_task, &FileSearchTask::progressChanged,
            this, &FileSearchEngine::progressChanged);
    connect(m_task, &FileSearchTask::searchFinished,
            this, &FileSearchEngine::searchFinished);

    // 线程真正结束后再回收对象；任务对象归本类所有，不交给 loader
    connect(m_task, &QThread::finished, this, [this]() {
        if (m_task != nullptr) {
            m_task->deleteLater();
            m_task = nullptr;
        }
    });

    m_task->start();
    return m_currentId;
}

void FileSearchEngine::cancel()
{
    if (m_task != nullptr) {
        m_task->requestCancel();
    }
}

void FileSearchEngine::cancelAndWait(int timeoutMs)
{
    if (m_task == nullptr) {
        m_currentId = 0;
        return;
    }

    m_task->requestCancel();
    if (m_task->isRunning()) {
        m_task->wait(static_cast<unsigned long>(qMax(0, timeoutMs)));
    }
    discardTask();
}

bool FileSearchEngine::isRunning() const
{
    return (m_task != nullptr) && m_task->isRunning();
}

void FileSearchEngine::discardTask()
{
    if (m_task == nullptr) {
        return;
    }

    // finished 的排队槽可能还没执行：这里主动断开并回收，避免重复 deleteLater
    m_task->disconnect(this);
    if (m_task->isRunning()) {
        m_task->wait(static_cast<unsigned long>(3000));
    }
    m_task->deleteLater();
    m_task = nullptr;
    m_currentId = 0;
}
