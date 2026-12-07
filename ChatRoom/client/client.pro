QT += core gui widgets network
CONFIG += c++17 console
TEMPLATE = app
TARGET = ChatClient
INCLUDEPATH += $$PWD/../shared
SOURCES += main.cpp chatclient.cpp mainwindow.cpp ../shared/protocol.cpp
HEADERS += chatclient.h mainwindow.h
RESOURCES += res.qrc
QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8
