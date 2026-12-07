#ifndef MARKION_APPSERVICE_H
#define MARKION_APPSERVICE_H

#include <QObject>
#include <QSettings>
#include <QStringList>

// Requests to open documents (command line, D-Bus from the file manager and other apps) and the app settings.
// The D-Bus name is <OrganizationName>.<ApplicationName> from the desktop file's [X-Sailjail] section, the only
// name Sailjail lets the app own; sailjaild starts the app for it through ExecDBus when it is not running.
class AppService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "local.markion.Markion")
    Q_PROPERTY(qreal fontScale READ fontScale WRITE setFontScale NOTIFY fontScaleChanged)
    Q_PROPERTY(QString readingScheme READ readingScheme WRITE setReadingScheme NOTIFY readingSchemeChanged)
    Q_PROPERTY(bool grain READ grain WRITE setGrain NOTIFY grainChanged)
    Q_PROPERTY(QStringList nameFilters READ nameFilters CONSTANT)
public:
    static const char *const ServiceName;
    static const char *const ObjectPath;
    static const char *const Interface;

    explicit AppService(QObject *parent = nullptr);

    qreal fontScale() const { return m_fontScale; }
    void setFontScale(qreal scale);
    // Colour scheme of the reading view: an id from qml/js/Schemes.js; unknown ids fall back to Ambience.
    QString readingScheme() const { return m_readingScheme; }
    void setReadingScheme(const QString &id);
    bool grain() const { return m_grain; }
    void setGrain(bool on);
    QStringList nameFilters() const;

    void addPending(const QStringList &inputs);
    Q_INVOKABLE QStringList takePending();
    Q_INVOKABLE bool isMarkdownFile(const QString &path) const;
    Q_INVOKABLE QString localPath(const QString &input) const;
    Q_INVOKABLE bool fileExists(const QString &path) const;

public slots:
    // Called by libcontentaction (X-Maemo-Method in the desktop file) with file URIs.
    Q_SCRIPTABLE void openFiles(const QStringList &uris);
    Q_SCRIPTABLE void activate();

signals:
    void openRequested();
    void activateRequested();
    void fontScaleChanged();
    void readingSchemeChanged();
    void grainChanged();

private:
    QStringList m_pending;
    QSettings m_settings;
    qreal m_fontScale = 1.0;
    QString m_readingScheme;
    bool m_grain = true;
};

#endif
