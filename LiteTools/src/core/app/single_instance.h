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
      · `QLocalServer` / `QLocalSocket`：第二次启动时通知已运行实例激活窗口，
        或转交外部桌面快捷键的触发请求。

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

    /*!
        \brief 向主实例发送一条命令。

        当前协议：
          · `ACTIVATE`：激活主窗口（缺省）；
          · `SHORTCUT <owner>`：触发 owner 对应的全局快捷键回调。

        \return 命令是否成功写入
    */
    bool notifyPrimary(const QString& command, int timeoutMs = 500);

    //! 由数据目录派生稳定的服务器名（同一数据目录 → 同一实例通道）
    static QString makeServerName(const QString& dataDir);

    //! 生成 "SHORTCUT <owner>" 命令（桌面快捷键桥使用）
    static QString makeShortcutCommand(int ownerId);

signals:
    void activationRequested();

    //! 收到外部快捷键触发命令；ownerId 由 GlobalShortcutService 分配
    void shortcutRequested(int ownerId);

private:
    void onNewConnection();

    QString m_lockFilePath;
    QString m_serverName;
    std::unique_ptr<QLockFile> m_lock;
    std::unique_ptr<QLocalServer> m_server;
};

} // namespace litetools

#endif // LITETOOLS_CORE_APP_SINGLE_INSTANCE_H
