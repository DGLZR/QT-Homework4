#include "mainwindow.h"

#include "chatserver.h"
#include "protocol.h"

#include <QDateTime>
#include <QFile>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTextStream>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_server(new ChatServer(this))
{
    setWindowTitle(QStringLiteral("多线程聊天室服务器  |  梁展榕  2023423330214"));
    setMinimumSize(920, 660);
    resize(1080, 760);
    setWindowIcon(QIcon(QStringLiteral(":/icons/server.svg")));

    auto *root = new QWidget(this);
    root->setObjectName(QStringLiteral("root"));
    auto *rootLayout = new QVBoxLayout(root);
    rootLayout->setContentsMargins(24, 22, 24, 20);
    rootLayout->setSpacing(16);

    auto *header = new QFrame(root);
    header->setObjectName(QStringLiteral("headerCard"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(22, 18, 22, 18);
    headerLayout->setSpacing(16);

    auto *mark = new QLabel(QStringLiteral("Qt"), header);
    mark->setObjectName(QStringLiteral("brandMark"));
    mark->setAlignment(Qt::AlignCenter);
    mark->setFixedSize(52, 52);
    headerLayout->addWidget(mark);

    auto *titleBox = new QVBoxLayout;
    titleBox->setSpacing(3);
    auto *title = new QLabel(QStringLiteral("多线程聊天室 · 服务器控制台"), header);
    title->setObjectName(QStringLiteral("title"));
    auto *subtitle = new QLabel(
        QStringLiteral("梁展榕  2023423330214    /    JSON 单行协议    /    每连接独立工作线程"), header);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    headerLayout->addLayout(titleBox, 1);

    m_stateLabel = new QLabel(header);
    m_stateLabel->setObjectName(QStringLiteral("statePill"));
    m_stateLabel->setAlignment(Qt::AlignCenter);
    m_stateLabel->setMinimumWidth(118);
    headerLayout->addWidget(m_stateLabel);

    rootLayout->addWidget(header);

    auto *controlCard = new QFrame(root);
    controlCard->setObjectName(QStringLiteral("controlCard"));
    auto *controlLayout = new QHBoxLayout(controlCard);
    controlLayout->setContentsMargins(20, 16, 20, 16);
    controlLayout->setSpacing(14);

    auto *portLabel = new QLabel(QStringLiteral("监听端口"), controlCard);
    portLabel->setObjectName(QStringLiteral("fieldLabel"));
    m_portSpin = new QSpinBox(controlCard);
    m_portSpin->setObjectName(QStringLiteral("portSpin"));
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(Protocol::DefaultPort);
    m_portSpin->setMinimumHeight(42);
    m_portSpin->setSuffix(QStringLiteral("  TCP"));

    m_toggleButton = new QPushButton(QStringLiteral("启动服务器"), controlCard);
    m_toggleButton->setObjectName(QStringLiteral("primaryButton"));
    m_toggleButton->setMinimumHeight(44);
    m_toggleButton->setMinimumWidth(150);
    m_toggleButton->setCursor(Qt::PointingHandCursor);

    controlLayout->addWidget(portLabel);
    controlLayout->addWidget(m_portSpin);
    controlLayout->addSpacing(8);
    controlLayout->addWidget(m_toggleButton);
    controlLayout->addStretch(1);

    auto *countBox = new QFrame(controlCard);
    countBox->setObjectName(QStringLiteral("countBox"));
    auto *countLayout = new QHBoxLayout(countBox);
    countLayout->setContentsMargins(16, 8, 16, 8);
    countLayout->setSpacing(10);
    m_countLabel = new QLabel(QStringLiteral("0"), countBox);
    m_countLabel->setObjectName(QStringLiteral("countNumber"));
    m_countLabel->setAlignment(Qt::AlignCenter);
    m_countLabel->setFixedWidth(42);
    auto *countCaption = new QLabel(QStringLiteral("在线用户"), countBox);
    countCaption->setObjectName(QStringLiteral("countCaption"));
    countLayout->addWidget(m_countLabel);
    countLayout->addWidget(countCaption);
    controlLayout->addWidget(countBox);
    rootLayout->addWidget(controlCard);

    auto *content = new QHBoxLayout;
    content->setSpacing(16);

    auto *usersCard = new QFrame(root);
    usersCard->setObjectName(QStringLiteral("panelCard"));
    usersCard->setMinimumWidth(238);
    usersCard->setMaximumWidth(300);
    auto *usersLayout = new QVBoxLayout(usersCard);
    usersLayout->setContentsMargins(16, 16, 16, 16);
    usersLayout->setSpacing(12);
    auto *usersTitle = new QLabel(QStringLiteral("在线成员"), usersCard);
    usersTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_userList = new QListWidget(usersCard);
    m_userList->setObjectName(QStringLiteral("userList"));
    m_userList->setSpacing(3);
    m_userList->setSelectionMode(QAbstractItemView::NoSelection);
    usersLayout->addWidget(usersTitle);
    usersLayout->addWidget(m_userList, 1);
    auto *usersHint = new QLabel(QStringLiteral("昵称去重 · 实时同步"), usersCard);
    usersHint->setObjectName(QStringLiteral("hint"));
    usersLayout->addWidget(usersHint);
    content->addWidget(usersCard);

    auto *logCard = new QFrame(root);
    logCard->setObjectName(QStringLiteral("panelCard"));
    auto *logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(16, 16, 16, 16);
    logLayout->setSpacing(12);
    auto *logTitleRow = new QHBoxLayout;
    auto *logTitle = new QLabel(QStringLiteral("服务器日志"), logCard);
    logTitle->setObjectName(QStringLiteral("sectionTitle"));
    logTitleRow->addWidget(logTitle);
    logTitleRow->addStretch(1);
    m_clearLogButton = new QPushButton(QStringLiteral("清空"), logCard);
    m_clearLogButton->setObjectName(QStringLiteral("ghostButton"));
    m_clearLogButton->setCursor(Qt::PointingHandCursor);
    logTitleRow->addWidget(m_clearLogButton);
    logLayout->addLayout(logTitleRow);
    m_logView = new QPlainTextEdit(logCard);
    m_logView->setObjectName(QStringLiteral("logView"));
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(5000);
    m_logView->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    QFont mono(QStringLiteral("Cascadia Mono"));
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSize(10);
    m_logView->setFont(mono);
    logLayout->addWidget(m_logView, 1);
    content->addWidget(logCard, 1);
    rootLayout->addLayout(content, 1);

    auto *footer = new QLabel(
        QStringLiteral("主线程集中处理广播与私聊  ·  发送队列上限 64 包  ·  慢客户端自动断开"), root);
    footer->setObjectName(QStringLiteral("footer"));
    rootLayout->addWidget(footer);

    setCentralWidget(root);

    connect(m_toggleButton, &QPushButton::clicked, this, &MainWindow::toggleServer);
    connect(m_clearLogButton, &QPushButton::clicked, m_logView, &QPlainTextEdit::clear);
    connect(m_server, &ChatServer::log, this, &MainWindow::appendLog);
    connect(m_server, &ChatServer::usersChanged, this, &MainWindow::updateUsers);
    connect(m_server, &ChatServer::stateChanged, this, &MainWindow::updateState);

    applyInitialState();
    appendLog(QStringLiteral("服务器就绪。选择端口后点击“启动服务器”。"));
    appendLog(QStringLiteral("协议：UTF-8 JSON + \\n，单包最大 64KB，默认端口 6029。"));
}

MainWindow::~MainWindow() = default;

bool MainWindow::setLogFile(const QString &filePath)
{
    if (m_logFile) {
        m_logFile->close();
        delete m_logFile;
        m_logFile = nullptr;
    }
    m_logFile = new QFile(filePath, this);
    if (!m_logFile->open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
        return false;
    return true;
}

void MainWindow::startOnPort(int port)
{
    if (port < 1 || port > 65535)
        return;
    m_portSpin->setValue(port);
    if (!m_server->isListening() && !m_server->start(static_cast<quint16>(port)))
        m_stateLabel->setText(QStringLiteral("启动失败"));
}

void MainWindow::toggleServer()
{
    if (m_server->isListening()) {
        m_server->stop();
        return;
    }

    const quint16 port = static_cast<quint16>(m_portSpin->value());
    if (!m_server->start(port))
        m_stateLabel->setText(QStringLiteral("启动失败"));
}

void MainWindow::appendLog(const QString &text)
{
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"));
    const QString line = QStringLiteral("[%1] %2").arg(timestamp, text);
    m_logView->appendPlainText(line);
    if (m_logFile) {
        QTextStream stream(m_logFile);
        stream.setEncoding(QStringConverter::Utf8);
        stream << line << QLatin1Char('\n');
        stream.flush();
        m_logFile->flush();
    }
}

void MainWindow::updateUsers(const QStringList &users)
{
    const QString selected = m_userList->currentItem() ? m_userList->currentItem()->text() : QString();
    m_userList->clear();
    m_userList->addItems(users);
    for (int i = 0; i < m_userList->count(); ++i) {
        QListWidgetItem *item = m_userList->item(i);
        item->setTextAlignment(Qt::AlignVCenter);
        if (item->text() == selected)
            m_userList->setCurrentItem(item);
    }
    m_countLabel->setText(QString::number(m_server->onlineCount()));
    if (users.isEmpty()) {
        auto *empty = new QListWidgetItem(QStringLiteral("暂无在线用户"), m_userList);
        empty->setTextAlignment(Qt::AlignCenter);
        empty->setFlags(Qt::NoItemFlags);
    }
}

void MainWindow::updateState(bool listening)
{
    m_stateLabel->setText(listening ? QStringLiteral("●  运行中")
                                    : QStringLiteral("○  已停止"));
    m_stateLabel->setProperty("running", listening);
    m_stateLabel->style()->unpolish(m_stateLabel);
    m_stateLabel->style()->polish(m_stateLabel);
    m_toggleButton->setText(listening ? QStringLiteral("停止服务器")
                                      : QStringLiteral("启动服务器"));
    m_toggleButton->setProperty("running", listening);
    m_toggleButton->style()->unpolish(m_toggleButton);
    m_toggleButton->style()->polish(m_toggleButton);
    m_portSpin->setEnabled(!listening);
    if (!listening) {
        m_userList->clear();
        auto *empty = new QListWidgetItem(QStringLiteral("暂无在线用户"), m_userList);
        empty->setTextAlignment(Qt::AlignCenter);
        empty->setFlags(Qt::NoItemFlags);
        m_countLabel->setText(QStringLiteral("0"));
    }
}

void MainWindow::applyInitialState()
{
    updateState(false);
    updateUsers({});
}
