# g++ jagger.cc -I. -DJAGGER_DEFAULT_MODEL="/usr/local/lib/jagger/model/kwdlc"

DESTDIR = $$PWD/../bin
TARGET = jagger
TEMPLATE = app
CONFIG += console
CONFIG -= qt
DEFINES += JAGGER_DEFAULT_MODEL=\\\"/usr/local/lib/jagger/model/kwdlc\\\"

INCLUDEPATH += ../jagger/src/

SOURCES = \
    ../jagger/src/jagger.cc

HEADERS += \
    ../jagger/src/ccedar_core.h \
    ../jagger/src/jagger.h
