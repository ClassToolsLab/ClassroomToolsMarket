include(../../deps/WECore/WEPaths.pri)

QT += core gui widgets
QT += statemachine
QT += network
CONFIG += c++20

TEMPLATE = lib
CONFIG += plugin
TARGET = ClassroomToolsMarket

LIBS += -luser32 -lshell32

win32 {
    CONFIG(debug, debug|release) {
        DESTDIR = ../../src/debug/$$WE_PACKAGES_DIR/ClassroomToolsMarket
    } else {
        DESTDIR = ../../src/release/$$WE_PACKAGES_DIR/ClassroomToolsMarket
    }
}
win32:CONFIG(release, debug|release): LIBS += -L../../src/release -lwecore
else:win32:CONFIG(debug, debug|release): LIBS += -L../../src/debug/ -lwecore

unix {
    target.path = $$[QT_INSTALL_PLUGINS]/generic
}
!isEmpty(target.path): INSTALLS += target

INCLUDEPATH += ../../deps/WECore/include
INCLUDEPATH += ../qfastgh
include(../../deps/WECore/WECore.pri)

SOURCES += \
    classroomtoolsmarketplugin.cpp \
    marketpage.cpp \
    marketstore.cpp \
    fastghtile.cpp

HEADERS += \
    classroomtoolsmarketplugin.h \
    marketpage.h \
    marketstore.h \
    fastghtile.h

DISTFILES += \
    ../qfastgh/qfastghinterface.h

RESOURCES += \
    resources.qrc

DISTFILES += \
    metadata.json
