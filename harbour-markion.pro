TARGET = harbour-markion
CONFIG += sailfishapp c++11
QT += dbus concurrent

# The version is written once, in rpm/harbour-markion.spec.
MARKION_VERSION = $$system(sed -n "s/^Version:[[:space:]]*//p" $$PWD/rpm/harbour-markion.spec)
DEFINES += MARKION_VERSION=\\\"$$MARKION_VERSION\\\"
QMAKE_EXTRA_TARGETS += versiondep
versiondep.target = main.o
versiondep.depends = $$PWD/rpm/harbour-markion.spec

include(third_party/md4c/md4c.pri)

SOURCES += \
    src/main.cpp \
    src/markdown.cpp \
    src/paths.cpp \
    src/document.cpp \
    src/history.cpp \
    src/appservice.cpp

HEADERS += \
    src/markdown.h \
    src/paths.h \
    src/document.h \
    src/history.h \
    src/appservice.h

DISTFILES += \
    qml/harbour-markion.qml \
    qml/cover/CoverPage.qml \
    qml/pages/StartPage.qml \
    qml/pages/DocumentPage.qml \
    qml/pages/ContentsPage.qml \
    qml/pages/LinkDialog.qml \
    qml/pages/TextPage.qml \
    qml/pages/SettingsPage.qml \
    qml/pages/AboutPage.qml \
    qml/components/BlockDelegate.qml \
    qml/components/MarkdownTable.qml \
    qml/components/GrainOverlay.qml \
    qml/components/grain.png \
    qml/js/Schemes.js \
    docs/generate-grain.py \
    rpm/harbour-markion.spec \
    harbour-markion.desktop \
    translations/*.ts \
    README.md \
    LICENSE

# Licenses live under the app's own data folder (Harbour allows no other location).
licenses.files = LICENSE
licenses.path = /usr/share/$${TARGET}/licenses
md4clicense.files = third_party/md4c/LICENSE
md4clicense.path = /usr/share/$${TARGET}/licenses/md4c
INSTALLS += licenses md4clicense

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172

# Internationalisation (https://docs.sailfishos.org/Reference/I18n/Application_Configuration/):
# English source strings; translations/harbour-markion.ts is the engineering English file lupdate keeps in sync.
CONFIG += sailfishapp_i18n
TRANSLATIONS += \
    translations/harbour-markion-sv.ts \
    translations/harbour-markion-da.ts \
    translations/harbour-markion-nb.ts \
    translations/harbour-markion-fi.ts \
    translations/harbour-markion-is.ts \
    translations/harbour-markion-de.ts \
    translations/harbour-markion-fr.ts \
    translations/harbour-markion-es.ts \
    translations/harbour-markion-it.ts \
    translations/harbour-markion-pl.ts \
    translations/harbour-markion-et.ts \
    translations/harbour-markion-lv.ts \
    translations/harbour-markion-lt.ts
