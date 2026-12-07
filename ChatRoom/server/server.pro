TEMPLATE = app
TARGET = ChatServer

QT += core gui widgets network

INCLUDEPATH += $$PWD/../shared
CONFIG += c++17

protocol_test {
    TARGET = protocol_test
    QT += testlib
    SOURCES += protocol_test.cpp \
               ../shared/protocol.cpp
    HEADERS += ../shared/protocol.h
} else {
    SOURCES += main.cpp \
               mainwindow.cpp \
               chatserver.cpp \
               clientworker.cpp \
               ../shared/protocol.cpp
    HEADERS += mainwindow.h \
               chatserver.h \
               clientworker.h \
               ../shared/protocol.h
    RESOURCES += res.qrc
}
