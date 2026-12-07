TARGET = markion-ui-tests
CONFIG += sailfishapp c++11 console
QT += quick qml gui concurrent
INCLUDEPATH += ../../src ../../third_party/md4c
SOURCES += smoke.cpp \
    ../../src/markdown.cpp ../../src/paths.cpp ../../src/document.cpp ../../src/history.cpp ../../src/appservice.cpp \
    ../../third_party/md4c/md4c.c ../../third_party/md4c/entity.c
HEADERS += ../../src/document.h ../../src/history.h ../../src/appservice.h ../../src/markdown.h ../../src/paths.h
DEFINES += SRCDIR=\\\"$$PWD\\\"
