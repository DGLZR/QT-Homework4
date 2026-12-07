#ifndef CHATCLIENT_H
#define CHATCLIENT_H
#include <QObject>
#include <QTcpSocket>
#include <QVariantMap>

class ChatClient : public QObject {
    Q_OBJECT
public:
    explicit ChatClient(QObject *parent=nullptr);
    void connectTo(const QString &host, quint16 port, const QString &nick);
    void sendText(const QString &text);
    void sendPrivate(const QString &recipient, const QString &text);
    void disconnect();
    bool isConnected() const { return m_loggedIn; }
    QString nickname() const { return m_nick; }
signals:
    void connected();
    void loggedIn(const QString &nickname);
    void usersChanged(const QStringList &users);
    void messageReceived(const QString &sender, const QString &text, bool priv);
    void errorReceived(const QString &text);
    void disconnected();
private slots:
    void onConnected();
    void onReadyRead();
    void onError(QAbstractSocket::SocketError e);
    void onDisconnected();
private:
    void processLine(const QByteArray &line);
    QTcpSocket m_socket;
    QByteArray m_buffer;
    QString m_nick;
    bool m_loggedIn=false;
};
#endif
