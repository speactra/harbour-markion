#include "appservice.h"
#include "markdown.h"
#include "paths.h"

#include <QFileInfo>
#include <QStandardPaths>

const char *const AppService::ServiceName = "local.markion.Markion";
const char *const AppService::ObjectPath = "/local/markion/Markion";
const char *const AppService::Interface = "local.markion.Markion";

namespace {
const qreal MinScale = 0.7;
const qreal MaxScale = 2.0;
}

AppService::AppService(QObject *parent)
    : QObject(parent)
    , m_settings(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + QStringLiteral("/markion.conf"),
                 QSettings::IniFormat)
{
    m_fontScale = qBound(MinScale, m_settings.value(QStringLiteral("fontScale"), 1.0).toReal(), MaxScale);
    m_readingScheme = m_settings.value(QStringLiteral("readingScheme"), QStringLiteral("ambience")).toString().left(32);
    m_grain = m_settings.value(QStringLiteral("grain"), true).toBool();
}

void AppService::setFontScale(qreal scale)
{
    scale = qBound(MinScale, scale, MaxScale);
    if (qFuzzyCompare(scale, m_fontScale))
        return;
    m_fontScale = scale;
    m_settings.setValue(QStringLiteral("fontScale"), scale);
    emit fontScaleChanged();
}

void AppService::setReadingScheme(const QString &id)
{
    const QString value = id.left(32);
    if (value == m_readingScheme)
        return;
    m_readingScheme = value;
    m_settings.setValue(QStringLiteral("readingScheme"), value);
    emit readingSchemeChanged();
}

void AppService::setGrain(bool on)
{
    if (on == m_grain)
        return;
    m_grain = on;
    m_settings.setValue(QStringLiteral("grain"), on);
    emit grainChanged();
}

QStringList AppService::nameFilters() const
{
    return Markdown::markdownNameFilters();
}

void AppService::addPending(const QStringList &inputs)
{
    // Only the first document of a request is opened; the reader shows one document at a time.
    for (const QString &input : inputs) {
        if (!input.trimmed().isEmpty()) {
            m_pending = QStringList{ input };
            break;
        }
    }
}

QStringList AppService::takePending()
{
    const QStringList pending = m_pending;
    m_pending.clear();
    return pending;
}

bool AppService::isMarkdownFile(const QString &path) const
{
    return Markdown::isMarkdownFile(path);
}

QString AppService::localPath(const QString &input) const
{
    return Paths::localPath(input);
}

bool AppService::fileExists(const QString &path) const
{
    return QFileInfo(path).isFile();
}

void AppService::openFiles(const QStringList &uris)
{
    addPending(uris);
    emit activateRequested();
    if (!m_pending.isEmpty())
        emit openRequested();
}

void AppService::activate()
{
    emit activateRequested();
}
