
DESTDIR = $$PWD/../bin
TARGET = dicfilter
TEMPLATE = app
CONFIG += console
CONFIG -= qt

INCLUDEPATH += $$PWD/../../Guitar/src/common/

SOURCE += \
    main.cpp

SOURCES += \
    ../../Guitar/src/common/unicode_conversion.cpp \
    main.cpp

HEADERS += \
    ../../Guitar/src/common/unicode_conversion.h