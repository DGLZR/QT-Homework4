#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class ChatServer;
class QFile;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    bool setLogFile(const QString &filePath);
    void startOnPort(int port);

private slots:
    void toggleServer();
    void appendLog(const QString &text);
    void updateUsers(const QStringList &users);
    void updateState(bool listening);

private:
    void applyInitialState();

    ChatServer *m_server = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QPushButton *m_toggleButton = nullptr;
    QPushButton *m_clearLogButton = nullptr;
    QLabel *m_stateLabel = nullptr;
    QLabel *m_countLabel = nullptr;
    QListWidget *m_userList = nullptr;
    QPlainTextEdit *m_logView = nullptr;
    QFile *m_logFile = nullptr;
};

#endif // MAINWINDOW_H
