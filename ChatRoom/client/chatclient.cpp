#include "chatclient.h"
#include "protocol.h"
#include <QJsonParseError>
#include <QJsonDocument>

ChatClient::ChatClient(QObject *parent) : QObject(parent) {
    connect(&m_socket,&QTcpSocket::connected,this,&ChatClient::onConnected);
    connect(&m_socket,&QTcpSocket::readyRead,this,&ChatClient::onReadyRead);
    connect(&m_socket,&QTcpSocket::disconnected,this,&ChatClient::onDisconnected);
    connect(&m_socket,&QAbstractSocket::errorOccurred,this,&ChatClient::onError);
}
void ChatClient::connectTo(const QString &host,quint16 port,const QString &nick) {
    m_nick=nick.trimmed();
    m_loggedIn=false; m_buffer.clear();
    m_socket.connectToHost(host,port);
}
void ChatClient::onConnected() { emit connected(); m_socket.write(Packet::buildPacket(Packet::makeLogin(m_nick))); }
void ChatClient::onReadyRead() {
    m_buffer += m_socket.readAll();
    if(m_buffer.size()>65536){ emit errorReceived("服务器数据过长，连接已关闭"); m_socket.abort(); return; }
    int pos;
    while((pos=m_buffer.indexOf('\n'))>=0){
        QByteArray line=m_buffer.left(pos); m_buffer.remove(0,pos+1);
        if(!line.isEmpty()) processLine(line);
    }
}
void ChatClient::processLine(const QByteArray &line){
    QVariantMap p; QString error;
    if(!Packet::parsePacket(line,p,&error)){ emit errorReceived("协议错误："+error); return; }
    const QString type=p.value("type").toString();
    if(type=="welcome"){ m_loggedIn=true; emit loggedIn(p.value("username").toString()); }
    else if(type=="users") emit usersChanged(p.value("userlist").toStringList());
    else if(type=="message"||type=="private")
        emit messageReceived(p.value("sender").toString(),p.value("text").toString(),type=="private");
    else if(type=="error") emit errorReceived(p.value("text").toString());
}
void ChatClient::sendText(const QString &text){
    if(!m_loggedIn||text.trimmed().isEmpty()) return;
    m_socket.write(Packet::buildPacket(Packet::makeMessage(m_nick,text.trimmed())));
}
void ChatClient::sendPrivate(const QString &recipient,const QString &text){
    if(!m_loggedIn||recipient.isEmpty()||text.trimmed().isEmpty()) return;
    m_socket.write(Packet::buildPacket(Packet::makePrivate(m_nick,recipient,text.trimmed())));
}
void ChatClient::disconnect(){ if(m_socket.state()!=QAbstractSocket::UnconnectedState) m_socket.disconnectFromHost(); }
void ChatClient::onDisconnected(){
    bool was=m_loggedIn; m_loggedIn=false;
    if(was) emit disconnected();
}
void ChatClient::onError(QAbstractSocket::SocketError e){
    if(e==QAbstractSocket::RemoteHostClosedError) return;
    emit errorReceived("连接错误："+m_socket.errorString());
    m_loggedIn=false;
}
