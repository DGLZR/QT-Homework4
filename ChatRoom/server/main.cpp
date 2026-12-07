#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QFile>
#include <QMessageBox>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("ChatServer"));
    QApplication::setOrganizationName(QStringLiteral("QtChatRoom"));

    QFile styleFile(QStringLiteral(":/style/style.qss"));
    if (styleFile.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(styleFile.readAll()));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("多线程聊天室服务器"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption portOption(QStringLiteral("port"),
                                  QStringLiteral("指定监听端口并自动启动（1-65535）"),
                                  QStringLiteral("N"));
    parser.addOption(portOption);
    QCommandLineOption logFileOption(QStringLiteral("log-file"),
                                     QStringLiteral("将带时间戳的服务器日志同时写入 UTF-8 文件"),
                                     QStringLiteral("path"));
    parser.addOption(logFileOption);
    parser.process(app);

    const QStringList positional = parser.positionalArguments();
    if (positional.size() > 1) {
        QMessageBox::warning(nullptr, QStringLiteral("参数错误"),
                             QStringLiteral("最多接受一个端口参数，请使用 --port N。"));
        return 1;
    }

    const QString portText = parser.isSet(portOption)
                                 ? parser.value(portOption)
                                 : positional.value(0);
    bool portValid = true;
    const int port = portText.isEmpty() ? 6029 : portText.toInt(&portValid);
    if (!portValid || port < 1 || port > 65535) {
        QMessageBox::warning(nullptr, QStringLiteral("参数错误"),
                             QStringLiteral("端口必须是 1-65535 之间的整数。"));
        return 1;
    }

    MainWindow window;
    if (parser.isSet(logFileOption)
        && !window.setLogFile(parser.value(logFileOption))) {
        QMessageBox::warning(nullptr, QStringLiteral("日志文件错误"),
                             QStringLiteral("无法写入日志文件：%1")
                                 .arg(parser.value(logFileOption)));
        return 1;
    }
    window.show();
    if (parser.isSet(portOption))
        QTimer::singleShot(0, &window, [&window, port] { window.startOnPort(port); });
    return app.exec();
}
