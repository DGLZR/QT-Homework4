#include "mainwindow.h"
#include "protocol.h"
#include <QCloseEvent>
#include <QColor>
#include <QDateTime>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent):QMainWindow(parent){
    setWindowTitle("多用户聊天室 — 梁展榕 2023423330214"); resize(960,680);
    m_stack=new QStackedWidget(this); setCentralWidget(m_stack);
    auto *login=new QWidget; auto *lv=new QVBoxLayout(login); lv->setContentsMargins(120,60,120,60); lv->addStretch();
    auto *title=new QLabel("多用户聊天室",login); title->setObjectName("title"); title->setAlignment(Qt::AlignCenter); lv->addWidget(title);
    auto *sub=new QLabel("基于 QTcpSocket · QThread · JSON 的多人实时通信",login); sub->setObjectName("subtitle"); sub->setAlignment(Qt::AlignCenter); lv->addWidget(sub); lv->addSpacing(28);
    auto addField=[&](const QString &name,QLineEdit *&field,const QString &text){
        auto *row=new QHBoxLayout; auto *lab=new QLabel(name); field=new QLineEdit(text); field->setMinimumHeight(38);
        row->addWidget(lab); row->addWidget(field,1); lv->addLayout(row);
    };
    addField("服务器地址",m_host,"127.0.0.1"); addField("昵称",m_nick,"同学");
    auto *pr=new QHBoxLayout; pr->addWidget(new QLabel("端口")); m_port=new QSpinBox; m_port->setRange(1,65535); m_port->setValue(Packet::kDefaultPort); m_port->setFixedWidth(130); pr->addWidget(m_port); pr->addStretch(); lv->addLayout(pr);
    lv->addSpacing(24); auto *go=new QPushButton("进入聊天室"); go->setObjectName("primary"); go->setMinimumHeight(42); lv->addWidget(go); lv->addSpacing(8);
    m_loginState=new QLabel("未连接",login); m_loginState->setObjectName("hint"); m_loginState->setAlignment(Qt::AlignCenter); lv->addWidget(m_loginState); lv->addStretch();
    m_stack->addWidget(login);

    auto *chat=new QWidget; auto *cv=new QVBoxLayout(chat); cv->setContentsMargins(18,16,18,16);
    auto *head=new QHBoxLayout; auto *room=new QLabel("刘文果的聊天室"); room->setObjectName("roomTitle"); head->addWidget(room); head->addStretch(); m_chatState=new QLabel("连接中",chat); head->addWidget(m_chatState);
    auto *leaveBtn=new QPushButton("退出"); leaveBtn->setObjectName("ghost"); head->addWidget(leaveBtn); cv->addLayout(head);
    auto *body=new QHBoxLayout; m_view=new QPlainTextEdit; m_view->setReadOnly(true); m_view->setObjectName("chatView"); body->addWidget(m_view,1);
    auto *side=new QVBoxLayout; side->addWidget(new QLabel("在线用户")); m_users=new QListWidget; m_users->setObjectName("userList"); side->addWidget(m_users,1);
    m_target=new QLabel("发送给：所有人"); side->addWidget(m_target); body->addLayout(side,0); cv->addLayout(body,1);
    auto *inputRow=new QHBoxLayout; m_input=new QLineEdit; m_input->setPlaceholderText("输入消息，Enter 发送；双击用户可私聊"); m_input->setMinimumHeight(40); inputRow->addWidget(m_input,1);
    m_send=new QPushButton("发送"); m_send->setObjectName("primary"); m_send->setMinimumWidth(100); inputRow->addWidget(m_send); cv->addLayout(inputRow);
    m_stack->addWidget(chat);
    connect(go,&QPushButton::clicked,this,&MainWindow::doLogin);
    connect(leaveBtn,&QPushButton::clicked,this,&MainWindow::leave);
    connect(m_send,&QPushButton::clicked,this,&MainWindow::send);
    connect(m_input,&QLineEdit::returnPressed,this,&MainWindow::send);
    connect(m_users,&QListWidget::itemDoubleClicked,this,&MainWindow::chooseRecipient);
    connect(&m_client,&ChatClient::loggedIn,this,&MainWindow::onLoggedIn);
    connect(&m_client,&ChatClient::usersChanged,this,&MainWindow::onUsers);
    connect(&m_client,&ChatClient::messageReceived,this,&MainWindow::onMessage);
    connect(&m_client,&ChatClient::errorReceived,this,&MainWindow::onError);
    connect(&m_client,&ChatClient::disconnected,this,&MainWindow::onGone);
    append("欢迎使用聊天室。请输入昵称登录。",QColor("#93a4c3"));
}
void MainWindow::loginAs(const QString &nick){m_nick->setText(nick);doLogin();}
void MainWindow::setPort(quint16 port){m_port->setValue(port);}
void MainWindow::doLogin(){
    QString nick=m_nick->text().trimmed();
    if(nick.isEmpty()){m_loginState->setText("昵称不能为空");return;}
    if(nick.size()>20){m_loginState->setText("昵称最多20个字符");return;}
    m_loginState->setText("正在连接…"); m_client.connectTo(m_host->text().trimmed(),quint16(m_port->value()),nick);
}
void MainWindow::onLoggedIn(const QString &nick){
    m_stack->setCurrentIndex(1); m_chatState->setStyleSheet("color:#4ade80"); m_chatState->setText("在线 · "+nick);
    append("已连接到服务器，可以开始聊天。",QColor("#4ade80"));
}
void MainWindow::onUsers(const QStringList &users){
    m_users->clear(); m_users->addItems(users);
    if(!m_recipient.isEmpty()&&!users.contains(m_recipient)){m_recipient.clear();m_target->setText("发送给：所有人");}
}
void MainWindow::onMessage(const QString &sender,const QString &text,bool priv){
    QString time=QDateTime::currentDateTime().toString("HH:mm:ss");
    append(QString("[%1] %2 %3 %4").arg(time,priv?"[私聊]":"",sender,text),priv?QColor("#fbbf24"):QColor());
}
void MainWindow::append(const QString &text,const QColor &c){
    auto fmt=m_view->currentCharFormat(); if(c.isValid())fmt.setForeground(c); else fmt.setForeground(QColor("#dbe7ff"));
    m_view->setCurrentCharFormat(fmt); m_view->appendPlainText(text);
}
void MainWindow::send(){
    QString text=m_input->text().trimmed(); if(text.isEmpty())return;
    if(m_recipient.isEmpty())m_client.sendText(text); else m_client.sendPrivate(m_recipient,text);
    append("我 → "+(m_recipient.isEmpty()?"所有人":m_recipient)+"："+text,QColor("#60a5fa")); m_input->clear();
}
void MainWindow::chooseRecipient(QListWidgetItem *item){
    m_recipient=item->text(); m_target->setText("私聊 → "+m_recipient); m_target->setStyleSheet("color:#fbbf24"); m_input->setFocus();
}
void MainWindow::leave(){m_client.disconnect();onGone();}
void MainWindow::onGone(){
    m_chatState->setStyleSheet("color:#f87171"); m_chatState->setText("已断开"); m_stack->setCurrentIndex(0); m_loginState->setStyleSheet("color:#f87171"); m_loginState->setText("连接已断开，可重新登录");
    if(m_demoTimer){m_demoTimer->stop();delete m_demoTimer;m_demoTimer=nullptr;}
}
void MainWindow::onError(const QString &text){
    if(m_stack->currentIndex()==0){m_loginState->setStyleSheet("color:#f87171");m_loginState->setText(text);}
    else {m_chatState->setStyleSheet("color:#f87171");m_chatState->setText(text);}
}
void MainWindow::setBusy(bool busy){m_send->setEnabled(busy);m_input->setEnabled(busy);}
void MainWindow::closeEvent(QCloseEvent *e){m_client.disconnect();e->accept();}
void MainWindow::autoDemo(const QString &nick){
    m_nick->setText(nick); doLogin(); m_demoStep=0; m_demoTimer=new QTimer(this);
    connect(m_demoTimer,&QTimer::timeout,this,[&](){
        ++m_demoStep;
        if(nick.startsWith("甲")){
            if(m_demoStep==3)m_client.sendText("大家好，我是甲！");
            if(m_demoStep==6)m_client.sendPrivate("乙","这是甲乙之间的私聊");
            if(m_demoStep==10)m_client.sendText("丙退出后，在线用户列表已同步。");
            if(m_demoStep==16)leave();
        }else if(nick.startsWith("乙")){
            if(m_demoStep==4)m_client.sendText("大家好，我是乙，收到甲的消息。");
            if(m_demoStep==9)m_client.sendText("广播测试：连续发送第三条消息。");
            if(m_demoStep==16)leave();
        }else{
            if(m_demoStep==5)m_client.sendText("我是丙，正在测试用户加入与退出。");
            if(m_demoStep==8)leave();
        }
    });
    m_demoTimer->start(1000);
}
