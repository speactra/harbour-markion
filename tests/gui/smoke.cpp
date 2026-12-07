// Real Silica UI check, offline and headless (QT_QPA_PLATFORM=minimal) in the aarch64 SDK build shell.
// Loads the unmodified qml/harbour-markion.qml with the real AppService and History, then Driver.qml walks the
// user flows. Any QML warning from the app's own files fails the run.
#include "appservice.h"
#include "document.h"
#include "history.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QtQml>
#include <cstdio>

static QStringList appWarnings;

// AppService::openFiles() (the D-Bus entry) minus ApplicationWindow.activate(), which needs a real compositor:
// the same pending queue and openRequested signal the app reacts to.
class TestService : public AppService
{
    Q_OBJECT
public:
    Q_INVOKABLE void openQuiet(const QStringList &uris)
    {
        addPending(uris);
        emit openRequested();
    }
};

static void handler(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    std::fprintf(stderr, "%s\n", qPrintable(msg));
    if (type != QtDebugMsg && type != QtInfoMsg && msg.contains(QStringLiteral("/qml/"))
        && !msg.contains(QStringLiteral("/usr/lib64/qt5/qml/")) && !msg.contains(QStringLiteral("tests/gui/Driver.qml")))
        appWarnings.append(msg);
}

static void write(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(data);
}

int main(int argc, char **argv)
{
    qInstallMessageHandler(handler);
    QTemporaryDir home;
    qputenv("XDG_CONFIG_HOME", (home.path() + "/config").toUtf8());
    qputenv("XDG_DATA_HOME", (home.path() + "/data").toUtf8());
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("local.markion"));
    app.setApplicationName(QStringLiteral("Markion"));

    const QString docs = home.path() + QString::fromUtf8("/Mina dokument åäö");
    QFile fixture(QStringLiteral(SRCDIR "/fixture.md"));
    fixture.open(QIODevice::ReadOnly);
    write(docs + QString::fromUtf8("/Läs mig – guide.md"), fixture.readAll());
    QString two = QString::fromUtf8("# Del två\n\nInledning.\n\n## Avsnitt A\n\n");
    for (int i = 0; i < 40; ++i)
        two += QString::fromUtf8("Stycke %1 i avsnitt A.\n\n").arg(i);
    two += QString::fromUtf8("## Avsnitt B\n\n");
    for (int i = 0; i < 40; ++i)
        two += QString::fromUtf8("Stycke %1 i avsnitt B.\n\n").arg(i);
    write(docs + QString::fromUtf8("/Del två.md"), two.toUtf8());
    write(docs + "/bild.pdf", "%PDF-1.4");
    QImage image(320, 160, QImage::Format_RGB32);
    image.fill(Qt::darkCyan);
    QDir().mkpath(docs + "/bilder");
    if (!image.save(docs + "/bilder/exempel bild.png", "PNG"))
        return 8;

    qmlRegisterType<MarkdownDocument>("Markion", 1, 0, "MarkdownDocument");
    qmlRegisterUncreatableType<BlockModel>("Markion", 1, 0, "BlockModel", QStringLiteral("Owned by MarkdownDocument"));
    TestService service;
    History history;
    // As if started with a file argument (Exec=harbour-markion %U).
    service.addPending(QStringList{ docs + QString::fromUtf8("/Del två.md") });
    QQuickView view;
    view.resize(540, 960);
    view.rootContext()->setContextProperty(QStringLiteral("markion"), &service);
    view.rootContext()->setContextProperty(QStringLiteral("history"), &history);
    view.rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral("test"));
    view.setSource(QUrl::fromLocalFile(QStringLiteral(SRCDIR "/../../qml/harbour-markion.qml")));
    if (view.status() != QQuickView::Ready)
        return 3;

    QQmlContext driverContext(view.rootContext());
    driverContext.setContextProperty(QStringLiteral("app"), view.rootObject());
    driverContext.setContextProperty(QStringLiteral("docsDir"), docs);
    driverContext.setContextProperty(QStringLiteral("qmlDir"), QUrl::fromLocalFile(QStringLiteral(SRCDIR "/../../qml/")).toString());
    QQmlComponent driverComponent(view.engine(), QUrl::fromLocalFile(QStringLiteral(SRCDIR "/Driver.qml")));
    QObject *driver = driverComponent.create(&driverContext);
    if (!driver) {
        std::fprintf(stderr, "%s\n", qPrintable(driverComponent.errorString()));
        return 5;
    }
    QObject::connect(view.engine(), &QQmlEngine::quit, &app, &QCoreApplication::quit);
    QTimer::singleShot(240000, &app, &QCoreApplication::quit);
    app.exec();

    const bool passed = driver->property("success").toBool();
    if (!passed)
        std::fprintf(stderr, "GUI stopped at step: %s\n", qPrintable(driver->property("stepName").toString()));
    for (const QString &w : appWarnings)
        std::fprintf(stderr, "APP WARNING: %s\n", qPrintable(w));
    std::printf("%s (%d app QML warnings)\n", passed && appWarnings.isEmpty() ? "PASS" : "FAIL", appWarnings.size());
    delete driver;
    return passed && appWarnings.isEmpty() ? 0 : 1;
}

#include "smoke.moc"
