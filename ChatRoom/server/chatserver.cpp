#include "chatserver.h"

#include "clientworker.h"
#include "protocol.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QThread>
#include <QTimer>

#include <functional>

using namespace Protocol;

namespace {

// Bypass QTcpServer::nextPendingConnection(), whose temporary QTcpSocket owns
// and closes the native descriptor. The accepted descriptor is handed directly
// to ClientWorker, where a QTcpSocket adopts it in the worker thread.
class DescriptorServer : public QTcpServer
{
public:
    explicit DescriptorServer(QObject *parent = nullptr) : QTcpServer(parent) {}
    std::function<void(qintptr)> descriptorReady;

protected:
    void incomingConnection(qintptr socketDescriptor) override
    {
        if (descriptorReady)
            descriptorReady(socketDescriptor);
    }
};

} // namespace

ChatServer::ChatServer(QObject *parent)
    : QObject(parent)
    , m_server(new DescriptorServer(this))
{
    auto *descriptorServer = static_cast<DescriptorServer *>(m_server);
    descriptorServer->descriptorReady = [this](qintptr descriptor) {
        acceptConnection(descriptor);
    };
}

ChatServer::~ChatServer()
{
    stop();

    // Normal stop is asynchronous so goodbye can flush without blocking the UI.
    // During application shutdown, give workers a short grace period, then force
    // a deterministic teardown so no socket/thread survives the process.
    QElapsedTimer grace;
    grace.start();
    while (!m_workers.isEmpty() && grace.elapsed() < 1200) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(1);
    }

    const auto workers = m_workers.keys();
    for (ClientWorker *worker : workers) {
        QMetaObject::invokeMethod(worker, "disconnectNow", Qt::BlockingQueuedConnection);
    }
    for (ClientWorker *worker : workers) {
        QThread *thread = m_workers.value(worker, nullptr);
        if (!thread)
            continue;
        thread->quit();
        if (!thread->wait(2000)) {
            thread->terminate();
            thread->wait(1000);
        }
        m_workers.remove(worker);
        m_clients.remove(worker);
        delete worker;
        delete thread;
    }
}

bool ChatServer::start(quint16 port)
{
    if (m_server->isListening())
        return true;

    m_stopping = false;
    if (!m_server->listen(QHostAddress::Any, port)) {
        const QString reason = m_server->errorString();
        emit log(QStringLiteral("启动失败：%1").arg(reason));
        emit stateChanged(false);
        return false;
    }

    emit log(QStringLiteral("服务器已启动，监听所有地址:%1")
                 .arg(QString::number(m_server->serverPort())));
    emit stateChanged(true);
    return true;
}

void ChatServer::stop()
{
    const bool wasListening = m_server->isListening();
    m_server->close();
    m_stopping = true;

    const auto workers = m_workers.keys();
    if (!workers.isEmpty()) {
        emit log(QStringLiteral("服务器停止：向 %1 个连接发送 goodbye 并关闭")
                     .arg(workers.size()));
    } else if (wasListening) {
        emit log(QStringLiteral("服务器已停止，端口已释放"));
    }

    // User-table removal happens on the UI thread. Workers remain in m_workers
    // until their queued disconnected signal arrives and their threads exit.
    m_clients.clear();
    if (!workers.isEmpty())
        emit usersChanged(users());

    for (ClientWorker *worker : workers) {
        const QByteArray goodbye = buildPacket(makeGoodbye());
        sendPacket(worker, goodbye);
        QMetaObject::invokeMethod(worker, "closeGracefully", Qt::QueuedConnection);
    }
    emit stateChanged(false);
}

bool ChatServer::isListening() const
{
    return m_server->isListening();
}

int ChatServer::onlineCount() const
{
    return m_clients.size();
}

QStringList ChatServer::users() const
{
    QStringList names = m_clients.values();
    names.sort();
    return names;
}

void ChatServer::acceptConnection(qintptr socketDescriptor)
{
    if (socketDescriptor < 0 || m_stopping) {
        QTcpSocket rejected;
        rejected.setSocketDescriptor(socketDescriptor, QAbstractSocket::ConnectedState);
        rejected.abort();
        return;
    }

    auto *thread = new QThread(this);
    auto *worker = new ClientWorker;
    worker->moveToThread(thread);
    m_workers.insert(worker, thread);

    connect(worker, &ClientWorker::packetReceived,
            this, &ChatServer::handlePacket, Qt::QueuedConnection);
    connect(worker, &ClientWorker::packetRejected,
            this, &ChatServer::handleRejectedPacket, Qt::QueuedConnection);
    connect(worker, &ClientWorker::transportError,
            this, &ChatServer::handleTransportError, Qt::QueuedConnection);
    connect(worker, &ClientWorker::disconnected,
            this, &ChatServer::handleDisconnected, Qt::QueuedConnection);
    connect(thread, &QThread::finished, this, [this, thread] {
        handleThreadFinished(thread);
    });

    const bool invoked = QMetaObject::invokeMethod(
        worker, "initialize", Qt::QueuedConnection,
        Q_ARG(qlonglong, static_cast<qlonglong>(socketDescriptor)));
    if (!invoked)
        emit log(QStringLiteral("错误：无法调度连接初始化，关闭该连接"));
    thread->start();
    emit log(QStringLiteral("新连接接入，等待登录"));
}

void ChatServer::handlePacket(ClientWorker *worker, const QByteArray &packet)
{
    if (!m_workers.contains(worker) || m_stopping)
        return;

    QVariantMap message;
    if (!parsePacket(packet, message)) {
        sendPacket(worker, buildPacket(makeError(QStringLiteral("JSON 数据包非法或超过 64KB"))));
        retireClient(worker, true);
        return;
    }

    const QString type = message.value(QStringLiteral("type")).toString();
    const auto currentName = m_clients.constFind(worker);

    if (type == QLatin1String("login")) {
        if (currentName != m_clients.constEnd()) {
            sendPacket(worker, buildPacket(makeError(QStringLiteral("当前连接已经登录"))));
            return;
        }

        const QString username = message.value(QStringLiteral("username")).toString().trimmed();
        if (username.isEmpty() || username.size() < 1 || username.size() > 20) {
            sendPacket(worker, buildPacket(makeError(QStringLiteral("昵称修剪后必须为 1-20 个字符"))));
            retireClient(worker, true);
            return;
        }

        for (const QString &existing : m_clients) {
            if (existing == username) {
                sendPacket(worker, buildPacket(makeError(QStringLiteral("昵称已被使用，请更换昵称"))));
                retireClient(worker, true);
                return;
            }
        }

        m_clients.insert(worker, username);
        emit log(QStringLiteral("用户 %1 上线，当前 %2 人在线").arg(username).arg(m_clients.size()));
        sendPacket(worker, buildPacket(makeWelcome(users())));
        emit usersChanged(users());
        broadcastUsers();
        return;
    }

    if (currentName == m_clients.constEnd()) {
        sendPacket(worker, buildPacket(makeError(QStringLiteral("请先发送 login 登录"))));
        return;
    }

    const QString sender = currentName.value();
    if (type == QLatin1String("message")) {
        if (!message.contains(QStringLiteral("text"))) {
            sendPacket(worker, buildPacket(makeError(QStringLiteral("message 缺少 text 字段"))));
            return;
        }
        const QString text = message.value(QStringLiteral("text")).toString();
        broadcastPacket(buildPacket(makeMessage(sender, text)));
        emit log(QStringLiteral("%1：%2").arg(sender, text.left(160)));
        return;
    }

    if (type == QLatin1String("private")) {
        const QString recipient = message.value(QStringLiteral("recipient")).toString().trimmed();
        if (recipient.isEmpty() || !message.contains(QStringLiteral("text"))) {
            sendPacket(worker, buildPacket(makeError(QStringLiteral("private 缺少 recipient 或 text 字段"))));
            return;
        }
        const QString text = message.value(QStringLiteral("text")).toString();
        const QByteArray wire = buildPacket(makePrivate(sender, recipient, text));
        bool delivered = false;
        for (auto it = m_clients.cbegin(); it != m_clients.cend(); ++it) {
            if (it.value() == recipient) {
                delivered = sendPacket(it.key(), wire);
                break;
            }
        }
        if (!delivered) {
            sendPacket(worker, buildPacket(makeError(QStringLiteral("私聊对象不在线"))));
            return;
        }
        emit log(QStringLiteral("%1 -> %2（私聊）：%3").arg(sender, recipient, text.left(160)));
        return;
    }

    if (type == QLatin1String("goodbye")) {
        sendPacket(worker, buildPacket(makeGoodbye()));
        retireClient(worker, true);
        emit log(QStringLiteral("用户 %1 主动离开").arg(sender));
        return;
    }

    sendPacket(worker, buildPacket(makeError(QStringLiteral("未知消息类型：%1").arg(type))));
}

void ChatServer::handleRejectedPacket(ClientWorker *worker, const QString &reason)
{
    if (!m_workers.contains(worker))
        return;
    emit log(QStringLiteral("协议拒绝：%1").arg(reason));
    sendPacket(worker, buildPacket(makeError(reason)));
    retireClient(worker, true);
}

void ChatServer::handleTransportError(ClientWorker *worker, const QString &error)
{
    if (m_workers.contains(worker))
        emit log(QStringLiteral("连接错误：%1").arg(error));
}

void ChatServer::handleDisconnected(ClientWorker *worker)
{
    if (!m_workers.contains(worker))
        return;

    const auto it = m_clients.constFind(worker);
    if (it != m_clients.constEnd())
        emit log(QStringLiteral("用户 %1 离线，当前 %2 人在线").arg(it.value()).arg(m_clients.size() - 1));

    removeClient(worker);
    cleanupWorker(worker);
    if (!m_stopping)
        broadcastUsers();
}

void ChatServer::cleanupWorker(ClientWorker *worker)
{
    QThread *thread = m_workers.take(worker);
    if (!thread)
        return;

    worker->deleteLater();
    thread->quit();
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
}

void ChatServer::handleThreadFinished(QThread *thread)
{
    for (auto it = m_workers.begin(); it != m_workers.end(); ++it) {
        if (it.value() != thread)
            continue;
        ClientWorker *worker = it.key();
        m_workers.erase(it);
        m_clients.remove(worker);
        if (!m_stopping)
            emit usersChanged(users());
        return;
    }
}

bool ChatServer::sendPacket(ClientWorker *worker, const QByteArray &packet)
{
    if (!m_workers.contains(worker))
        return false;

    // Reserve one of 64 queue slots in the UI thread. The worker releases a
    // slot only after the corresponding bytes have actually been written.
    if (!worker->tryAcquireOutboundSlot()) {
        emit log(QStringLiteral("慢客户端发送队列已满（64 包），强制断开"));
        removeClient(worker);
        QMetaObject::invokeMethod(worker, "disconnectNow", Qt::QueuedConnection);
        QTimer::singleShot(0, this, [this] {
            if (!m_stopping)
                broadcastUsers();
        });
        return false;
    }

    QMetaObject::invokeMethod(worker, "enqueuePacket", Qt::QueuedConnection,
                              Q_ARG(QByteArray, packet));
    return true;
}

void ChatServer::broadcastPacket(const QByteArray &packet)
{
    // Snapshot keys because detecting a slow client may remove entries.
    const auto workers = m_clients.keys();
    for (ClientWorker *worker : workers)
        sendPacket(worker, packet);
}

void ChatServer::broadcastUsers()
{
    if (m_stopping)
        return;
    const QByteArray wire = buildPacket(makeUsers(users()));
    broadcastPacket(wire);
}

void ChatServer::removeClient(ClientWorker *worker)
{
    if (m_clients.remove(worker) > 0)
        emit usersChanged(users());
}

void ChatServer::retireClient(ClientWorker *worker, bool graceful)
{
    if (!m_workers.contains(worker))
        return;

    removeClient(worker);
    if (graceful) {
        QMetaObject::invokeMethod(worker, "closeGracefully", Qt::QueuedConnection);
    } else {
        QMetaObject::invokeMethod(worker, "disconnectNow", Qt::QueuedConnection);
    }
    if (!m_stopping)
        broadcastUsers();
}
