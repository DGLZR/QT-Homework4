#ifndef CLIENTWORKER_H
#define CLIENTWORKER_H

#include <QByteArray>
#include <QMutex>
#include <QObject>
#include <QQueue>
#include <QSemaphore>
#include <QTcpSocket>

class QTimer;

class ClientWorker : public QObject
{
    Q_OBJECT

public:
    explicit ClientWorker(QObject *parent = nullptr);
    ~ClientWorker() override;

    QTcpSocket *socket() const;
    bool tryAcquireOutboundSlot();

public slots:
    void initialize(qlonglong socketDescriptor);
    void enqueuePacket(const QByteArray &packet);
    void closeGracefully();
    void disconnectNow();

signals:
    void packetReceived(ClientWorker *worker, const QByteArray &packet);
    void packetRejected(ClientWorker *worker, const QString &reason);
    void transportError(ClientWorker *worker, const QString &error);
    void disconnected(ClientWorker *worker);

private slots:
    void readReady();
    void bytesWritten(qint64 byteCount);
    void socketDisconnected();

private:
    void rejectCurrentInput(const QString &reason);
    void writePending();
    void notifyDisconnected();

    QTcpSocket *m_socket = nullptr;
    QByteArray m_inputBuffer;
    QTimer *m_closeTimer = nullptr;

    mutable QMutex m_queueMutex;
    QQueue<QByteArray> m_outbound;
    QSemaphore m_freeSlots{64};
    bool m_flushing = false;
    qint64 m_pendingBytes = 0;
    qint64 m_writtenBytes = 0;
    bool m_closeRequested = false;
    bool m_disconnectNotified = false;
};

#endif // CLIENTWORKER_H
