#include "appservice.h"
#include "document.h"
#include "history.h"

#include <sailfishapp.h>

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QScopedPointer>
#include <QtQml>

int main(int argc, char *argv[])
{
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // Same names as [X-Sailjail] in the desktop file: the config and data folders Sailjail allows.
    app->setOrganizationName(QStringLiteral("local.markion"));
    app->setApplicationName(QStringLiteral("Markion"));
    app->setApplicationVersion(QStringLiteral(MARKION_VERSION));

    QStringList files;
    const QStringList args = app->arguments().mid(1);
    for (const QString &arg : args)
        if (!arg.startsWith(QLatin1Char('-')))
            files.append(arg);

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (bus.isConnected() && bus.interface() && bus.interface()->isServiceRegistered(QLatin1String(AppService::ServiceName))) {
        // Already running (e.g. started again from a terminal): hand the document over and quit.
        QDBusMessage call = QDBusMessage::createMethodCall(QLatin1String(AppService::ServiceName), QLatin1String(AppService::ObjectPath),
                                                           QLatin1String(AppService::Interface),
                                                           files.isEmpty() ? QStringLiteral("activate") : QStringLiteral("openFiles"));
        if (!files.isEmpty())
            call << files;
        const QDBusMessage reply = bus.call(call, QDBus::Block, 5000);
        if (reply.type() == QDBusMessage::ReplyMessage)
            return 0;
    }

    qmlRegisterType<MarkdownDocument>("Markion", 1, 0, "MarkdownDocument");
    qmlRegisterUncreatableType<BlockModel>("Markion", 1, 0, "BlockModel", QStringLiteral("Owned by MarkdownDocument"));

    AppService service;
    service.addPending(files);
    History history;

    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->rootContext()->setContextProperty(QStringLiteral("markion"), &service);
    view->rootContext()->setContextProperty(QStringLiteral("history"), &history);
    view->rootContext()->setContextProperty(QStringLiteral("appVersion"), app->applicationVersion());
    view->setSource(SailfishApp::pathTo(QStringLiteral("qml/harbour-markion.qml")));
    view->show();

    // Registered once the UI exists, so a request that started the app is handled right away.
    if (bus.isConnected()) {
        if (!bus.registerObject(QLatin1String(AppService::ObjectPath), &service, QDBusConnection::ExportScriptableSlots))
            qWarning("Markion: could not register the D-Bus object");
        else if (!bus.registerService(QLatin1String(AppService::ServiceName)))
            qWarning("Markion: could not register the D-Bus service name");
    }

    return app->exec();
}
