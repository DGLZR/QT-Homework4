#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QMainWindow>
#include <QColor>
#include "chatclient.h"
class QStackedWidget; class QLineEdit; class QPlainTextEdit; class QListWidget; class QListWidgetItem; class QLabel; class QPushButton; class QSpinBox;
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent=nullptr);
    void autoDemo(const QString &nick);
    void loginAs(const QString &nick);
    void setPort(quint16 port);
protected: void closeEvent(QCloseEvent*) override;
private slots:
    void doLogin(); void leave(); void send(); void chooseRecipient(QListWidgetItem*);
    void onUsers(const QStringList&); void onMessage(const QString&,const QString&,bool);
    void onError(const QString&); void onLoggedIn(const QString&); void onGone();
private:
    void append(const QString&,const QColor&); void setBusy(bool);
    QStackedWidget *m_stack; QLineEdit *m_host,*m_nick,*m_input; QSpinBox *m_port;
    QPlainTextEdit *m_view; QListWidget *m_users; QLabel *m_loginState,*m_chatState,*m_target; QPushButton *m_send;
    ChatClient m_client; QString m_recipient; QTimer *m_demoTimer=nullptr; int m_demoStep=0;
};
#endif
