#include "app/single_instance.h"

#include "log/logger.h"

#include <QCryptographicHash>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>

#include <utility>

namespace litetools {
namespace {

const QString kLogCategory = QStringLiteral("lt.app");
const QByteArray kShortcutCommandPrefix = QByteArrayLiteral("SHORTCUT ");

} // namespace

SingleInstance::SingleInstance(QString lockFilePath, QString serverName, QObject* parent)
    : QObject(parent)
    , m_lockFilePath(std::move(lockFilePath))
    , m_serverName(std::move(serverName))
{
}

SingleInstance::~SingleInstance()
{
    if (m_server) {
        m_server->close();
        m_server.reset();
    }
    if (m_lock) {
        m_lock->unlock();
        m_lock.reset();
    }
}

QString SingleInstance::makeServerName(const QString& dataDir)
{
    // 用数据目录的哈希做名字：不同数据目录可以并行运行（测试/便携模式），
    // 同一数据目录必然落到同一条通知通道。
    const QByteArray digest = QCryptographicHash::hash(
        dataDir.toUtf8(), QCryptographicHash::Sha1).toHex().left(16);
    return QStringLiteral("LiteTools-%1").arg(QString::fromLatin1(digest));
}

QString SingleInstance::makeShortcutCommand(int ownerId)
{
    return QStringLiteral("SHORTCUT %1").arg(ownerId);
}

SingleInstance::AcquireResult SingleInstance::acquire(QString* errorMessage)
{
    m_lock = std::make_unique<QLockFile>(m_lockFilePath);
    m_lock->setStaleLockTime(30000); // 崩溃残留的锁 30 秒后视为失效

    if (!m_lock->tryLock(0)) {
        const QLockFile::LockError lockError = m_lock->error();
        m_lock.reset();

        if (lockError == QLockFile::LockFailedError) {
            return AcquireResult::Secondary;
        }
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("无法获取单实例锁：%1（错误码 %2）")
                                .arg(m_lockFilePath)
                                .arg(static_cast<int>(lockError));
        }
        return AcquireResult::Failed;
    }

    // 清除可能残留的旧套接字文件，否则 listen 会失败
    QLocalServer::removeServer(m_serverName);

    m_server = std::make_unique<QLocalServer>();
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(m_serverName)) {
        // 锁已经拿到，激活通道失败只影响"再次启动时自动前置窗口"，不影响主流程
        logWarn(kLogCategory,
                QStringLiteral("单实例通知通道不可用（再次启动不会自动激活窗口）：%1")
                    .arg(m_server->errorString()));
        m_server.reset();
    } else {
        connect(m_server.get(), &QLocalServer::newConnection,
                this, &SingleInstance::onNewConnection);
    }

    return AcquireResult::Primary;
}

bool SingleInstance::notifyPrimary(int timeoutMs)
{
    return notifyPrimary(QStringLiteral("ACTIVATE"), timeoutMs);
}

bool SingleInstance::notifyPrimary(const QString& command, int timeoutMs)
{
    QLocalSocket socket;
    socket.connectToServer(m_serverName);
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }

    QByteArray payload = command.trimmed().toUtf8();
    if (payload.isEmpty()) {
        payload = QByteArrayLiteral("ACTIVATE");
    }
    payload.append('\n');

    if (socket.write(payload) != payload.size()) {
        socket.abort();
        return false;
    }
    if (!socket.waitForBytesWritten(timeoutMs)) {
        socket.abort();
        return false;
    }

    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState) {
        socket.waitForDisconnected(timeoutMs);
    }
    return true;
}

void SingleInstance::onNewConnection()
{
    if (!m_server) {
        return;
    }

    while (m_server->hasPendingConnections()) {
        QLocalSocket* socket = m_server->nextPendingConnection();
        if (socket == nullptr) {
            break;
        }

        socket->waitForReadyRead(100);
        const QByteArray payload = socket->readAll().trimmed();
        socket->disconnectFromServer();
        socket->deleteLater();

        if (payload.startsWith(kShortcutCommandPrefix)) {
            bool ok = false;
            const int ownerId =
                payload.mid(kShortcutCommandPrefix.size()).trimmed().toInt(&ok);
            if (!ok || ownerId <= 0) {
                logWarn(kLogCategory,
                        QStringLiteral("收到无效的外部快捷键请求：%1")
                            .arg(QString::fromUtf8(payload)));
                continue;
            }

            logInfo(kLogCategory,
                    QStringLiteral("收到外部快捷键触发请求（owner=%1）。").arg(ownerId));
            emit shortcutRequested(ownerId);
            continue;
        }

        emit activationRequested();
    }
}

} // namespace litetools
