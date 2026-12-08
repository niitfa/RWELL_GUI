#-------------------------------------------------
#
# Project created by QtCreator 2025-06-27T10:25:31
#
#-------------------------------------------------

QT       += core gui
QT       += network
QT       += printsupport

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = RWELL_GUI
TEMPLATE = app

# версия ПО (показывается в заголовке окна)
APP_VERSION_STR = 1.7.4
DEFINES += APP_VERSION_STR=\\\"$$APP_VERSION_STR\\\"

# The following define makes your compiler emit warnings if you use
# any feature of Qt which has been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

CONFIG += c++11
SOURCES += $$files("*.cpp", true)
HEADERS += $$files("*.h", true)
FORMS += $$files("*.ui", true)
RESOURCES += \
        icons.qrc \
        settings.qrc
INCLUDEPATH += \
        src \
        src/util \
        src/widgets \
        src/windows \
        src/windows/mainwindow \
        src/windows/chamberwindow \
        src/graph \
        src/client \
        src/settings


# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
