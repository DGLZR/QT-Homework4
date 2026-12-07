#include "mainwindow.h"
#include <QApplication>
#include <QFile>
#include <QTextStream>
#include <QTimer>
int main(int argc,char **argv){
    QApplication a(argc,argv);
    QFile f(":/style.qss"); if(f.open(QFile::ReadOnly|QFile::Text)){QTextStream s(&f);s.setEncoding(QStringConverter::Utf8);a.setStyleSheet(s.readAll());}
    MainWindow w; w.show(); QString nick,loginNick;
    for(int i=1;i<argc;++i){
        const QString arg=QString::fromLocal8Bit(argv[i]);
        if(arg=="--auto"&&i+1<argc)nick=QString::fromLocal8Bit(argv[++i]);
        else if(arg=="--login"&&i+1<argc)loginNick=QString::fromLocal8Bit(argv[++i]);
        else if(arg=="--port"&&i+1<argc)w.setPort(quint16(QString::fromLocal8Bit(argv[++i]).toUShort()));
    }
    if(!loginNick.isEmpty())QTimer::singleShot(300,&w,[&w,loginNick]{w.loginAs(loginNick);});
    else if(!nick.isEmpty())QTimer::singleShot(500,&w,[&w,nick]{w.autoDemo(nick);});
    return a.exec();
}
