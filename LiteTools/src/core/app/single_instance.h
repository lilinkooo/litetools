#ifndef LITETOOLS_CORE_APP_SINGLE_INSTANCE_H
#define LITETOOLS_CORE_APP_SINGLE_INSTANCE_H

#include <QObject>
#include <QString>

#include <memory>

class QLocalServer;
class QLockFile;

namespace litetools {

/*!
    \brief 单实例保护与"唤醒已有实例"通道。

    组合使用两种机制：
      · `QLockFile`：跨平台的进程互斥，锁文件放在数据目录；
      · `QLocalServer` / `QLocalSocket`：第二次启动时通知已运行实例激活窗口。

    两者分开的原因：锁负责"是否唯一"，本地套接字负责"通知谁"。
    套接字创建失败（权限、命名冲突）不阻断主流程，只降级为"不会自动激活窗口"。
*/
class SingleInstance : public QObject
{
    Q_OBJECT

public:
    enum class AcquireResult {
        Primary,    //!< 拿到锁，本进程是主实例
        Secondary,  //!< 已有实例在运行
        Failed      //!< 非"已有实例"原因导致的失败（如权限）
    };

    SingleInstance(QString lockFilePath, QString serverName, QObject* parent = nullptr);
    ~SingleInstance() override;

    AcquireResult acquire(QString* errorMessage);

    //! 通知已运行的主实例激活窗口；返回是否送达
    bool notifyPrimary(int timeoutMs = 500);

    //! 由数据目录派生稳定的服务器名（同一数据目录 → 同一实例通道）
    static QString makeServerName(const QString& dataDir);

signals:
    void activationRequested();

private:
    void onNewConnection();

    QString m_lockFilePath;
    QString m_serverName;
    std::unique_ptr<QLockFile> m_lock;
    std::unique_ptr<QLocalServer> m_server;
};

} // namespace litetools

#endif // LITETOOLS_CORE_APP_SINGLE_INSTANCE_H
