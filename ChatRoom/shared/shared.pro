TEMPLATE = lib
CONFIG += staticlib
TARGET = chatprotocol
QT += core
CONFIG += c++17

SOURCES += protocol.cpp
HEADERS += protocol.h
DESTDIR = ../lib
