QT       += core gui widgets sql

CONFIG   += c++17

TARGET    = hospitalsystem
TEMPLATE  = app

SOURCES += \
    main.cpp \
    database.cpp \
    patientmodel.cpp \
    delegates.cpp \
    recorddialogs.cpp \
    login.cpp \
    mainwindow.cpp

HEADERS += \
    database.h \
    patientmodel.h \
    delegates.h \
    recorddialogs.h \
    login.h \
    mainwindow.h

FORMS += \
    login.ui \
    mainwindow.ui
