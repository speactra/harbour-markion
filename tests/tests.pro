TEMPLATE = app
TARGET = markion-tests
QT = core gui concurrent
CONFIG += c++11 console
CONFIG -= app_bundle
INCLUDEPATH += ../src ../third_party/md4c
SOURCES += tst_markion.cpp \
    ../src/markdown.cpp ../src/paths.cpp ../src/document.cpp ../src/history.cpp \
    ../third_party/md4c/md4c.c ../third_party/md4c/entity.c
HEADERS += ../src/document.h ../src/history.h ../src/markdown.h ../src/paths.h
