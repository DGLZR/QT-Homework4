#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QStringList>

class ClientWorker;
class QThread;

class ChatServer : public QObject
{
    Q_OBJECT

public:
    explicit ChatServer(QObject *parent = nullptr);
    ~ChatServer() override;

    bool start(quint16 port);
    void stop();
    bool isListening() const;
    int onlineCount() const;
    QStringList users() const;

signals:
    void log(const QString &text);
    void usersChanged(const QStringList &users);
    void stateChanged(bool listening);

public slots:
    void handlePacket(ClientWorker *worker, const QByteArray &packet);
    void handleRejectedPacket(ClientWorker *worker, const QString &reason);
    void handleTransportError(ClientWorker *worker, const QString &error);
    void handleDisconnected(ClientWorker *worker);

private slots:
    void acceptConnection(qintptr socketDescriptor);
    void broadcastUsers();

private:
    bool sendPacket(ClientWorker *worker, const QByteArray &packet);
    void broadcastPacket(const QByteArray &packet);
    void removeClient(ClientWorker *worker);
    void retireClient(ClientWorker *worker, bool graceful);
    void cleanupWorker(ClientWorker *worker);
    void handleThreadFinished(QThread *thread);

    QTcpServer *m_server = nullptr;
    QHash<ClientWorker *, QThread *> m_workers;
    QHash<ClientWorker *, QString> m_clients;
    bool m_stopping = false;
};

#endif // CHATSERVER_H
