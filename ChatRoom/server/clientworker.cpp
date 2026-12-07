#include "clientworker.h"

#include "protocol.h"

#include <QTimer>

ClientWorker::ClientWorker(QObject *parent)
    : QObject(parent)
    , m_closeTimer(new QTimer(this))
{
    m_closeTimer->setSingleShot(true);
    m_closeTimer->setInterval(2000);
    connect(m_closeTimer, &QTimer::timeout, this, &ClientWorker::disconnectNow);
}

ClientWorker::~ClientWorker() = default;

QTcpSocket *ClientWorker::socket() const
{
    return m_socket;
}

bool ClientWorker::tryAcquireOutboundSlot()
{
    return m_freeSlots.tryAcquire(1);
}

void ClientWorker::initialize(qlonglong socketDescriptor)
{
    if (m_socket) {
        notifyDisconnected();
        return;
    }

    // This slot runs in the worker thread, so the socket and all of its I/O are
    // created and used exclusively by this worker thread.
    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::readyRead,
            this, &ClientWorker::readReady);
    connect(m_socket, &QTcpSocket::bytesWritten,
            this, &ClientWorker::bytesWritten);
    connect(m_socket, &QTcpSocket::disconnected,
            this, &ClientWorker::socketDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError socketError) {
                if (socketError == QAbstractSocket::RemoteHostClosedError)
                    return;
                emit transportError(this, m_socket->errorString());
            });

    if (!m_socket->setSocketDescriptor(static_cast<qintptr>(socketDescriptor),
                                       QAbstractSocket::ConnectedState)) {
        emit transportError(this, m_socket->errorString());
        notifyDisconnected();
        return;
    }
}

void ClientWorker::enqueuePacket(const QByteArray &packet)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    {
        QMutexLocker locker(&m_queueMutex);
        m_outbound.enqueue(packet);
    }
    writePending();
}

void ClientWorker::readReady()
{
    if (!m_socket)
        return;

    m_inputBuffer.append(m_socket->readAll());
    for (;;) {
        const int newline = m_inputBuffer.indexOf('\n');
        if (newline < 0) {
            if (m_inputBuffer.size() > Protocol::MaxPacketSize)
                rejectCurrentInput(QStringLiteral("接收缓冲超过 64KB，连接已关闭"));
            return;
        }

        const qsizetype lineSize = newline + 1;
        if (lineSize > Protocol::MaxPacketSize) {
            rejectCurrentInput(QStringLiteral("单个数据包超过 64KB，连接已关闭"));
            return;
        }

        const QByteArray line = m_inputBuffer.left(lineSize);
        m_inputBuffer.remove(0, lineSize);
        emit packetReceived(this, line);
    }
}

void ClientWorker::rejectCurrentInput(const QString &reason)
{
    m_inputBuffer.clear();
    emit packetRejected(this, reason);
    disconnectNow();
}

void ClientWorker::writePending()
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;

    QByteArray packet;
    {
        QMutexLocker locker(&m_queueMutex);
        if (m_flushing)
            return;
        if (m_outbound.isEmpty()) {
            if (m_closeRequested)
                m_socket->disconnectFromHost();
            return;
        }
        packet = m_outbound.head();
        m_flushing = true;
        m_pendingBytes = packet.size();
        m_writtenBytes = 0;
    }

    // Do not remove the packet until bytesWritten confirms delivery. This
    // prevents unbounded growth inside QTcpSocket's own userspace buffer.
    const qint64 accepted = m_socket->write(packet);
    if (accepted < 0) {
        QMutexLocker locker(&m_queueMutex);
        m_flushing = false;
        disconnectNow();
    }
}

void ClientWorker::bytesWritten(qint64 byteCount)
{
    QMutexLocker locker(&m_queueMutex);
    if (!m_flushing)
        return;

    m_writtenBytes += byteCount;
    if (m_writtenBytes < m_pendingBytes)
        return;

    if (!m_outbound.isEmpty())
        m_outbound.dequeue();
    m_freeSlots.release(1);
    m_flushing = false;
    locker.unlock();

    writePending();
}

void ClientWorker::closeGracefully()
{
    m_closeRequested = true;
    m_closeTimer->start();
    writePending();
}

void ClientWorker::disconnectNow()
{
    m_closeTimer->stop();
    if (m_socket) {
        if (m_socket->state() != QAbstractSocket::UnconnectedState) {
            m_socket->abort();
        } else {
            notifyDisconnected();
        }
    } else {
        notifyDisconnected();
    }
}

void ClientWorker::socketDisconnected()
{
    notifyDisconnected();
}

void ClientWorker::notifyDisconnected()
{
    if (m_disconnectNotified)
        return;
    m_disconnectNotified = true;
    m_closeTimer->stop();
    emit disconnected(this);
}
