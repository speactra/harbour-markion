#include "paths.h"
#include "markdown.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>

namespace Paths {

namespace {

bool hasControl(const QString &s)
{
    for (const QChar ch : s)
        if (ch.unicode() < 0x20 || ch.unicode() == 0x7f)
            return true;
    return false;
}

// "scheme:" with a scheme of two or more characters, before any slash.
QString schemeOf(const QString &s)
{
    const int colon = s.indexOf(QLatin1Char(':'));
    if (colon < 2)
        return QString();
    for (int i = 0; i < colon; ++i) {
        const QChar ch = s.at(i);
        const bool ok = (ch.isLetter() && ch.unicode() < 0x80)
                        || (i > 0 && (ch.isDigit() || ch == QLatin1Char('+') || ch == QLatin1Char('-') || ch == QLatin1Char('.')));
        if (!ok)
            return QString();
    }
    return s.left(colon).toLower();
}

QVariantMap localTarget(const QString &path, const QString &fragment)
{
    QVariantMap result;
    QString target = path;
    QFileInfo info(target);
    if (info.isDir()) {
        // A link to a folder of a documentation set opens its README or index.
        const QStringList names = { QStringLiteral("README.md"), QStringLiteral("readme.md"), QStringLiteral("Readme.md"),
                                    QStringLiteral("README.markdown"), QStringLiteral("index.md") };
        bool found = false;
        for (const QString &name : names) {
            const QFileInfo candidate(QDir(target).filePath(name));
            if (candidate.isFile()) {
                target = candidate.absoluteFilePath();
                info = candidate;
                found = true;
                break;
            }
        }
        if (!found) {
            result.insert(QStringLiteral("kind"), QStringLiteral("file"));
            result.insert(QStringLiteral("path"), target);
            result.insert(QStringLiteral("display"), target);
            return result;
        }
    }
    result.insert(QStringLiteral("path"), target);
    result.insert(QStringLiteral("display"), target);
    result.insert(QStringLiteral("fragment"), fragment);
    if (!info.exists())
        result.insert(QStringLiteral("kind"), QStringLiteral("missing"));
    else if (!Markdown::isMarkdownFile(target))
        result.insert(QStringLiteral("kind"), QStringLiteral("file")); // never handed to other apps
    else
        result.insert(QStringLiteral("kind"), QStringLiteral("document"));
    return result;
}

} // namespace

QString localPath(const QString &input)
{
    const QString s = input.trimmed();
    if (s.isEmpty() || hasControl(s))
        return QString();
    const QString scheme = schemeOf(s);
    if (!scheme.isEmpty()) {
        if (scheme != QLatin1String("file"))
            return QString();
        const QUrl url(s);
        if (!url.isValid() || !url.isLocalFile() || (!url.host().isEmpty() && url.host() != QLatin1String("localhost")))
            return QString();
        // file://localhost/x is the same as file:///x (toLocalFile() would keep the host as a UNC part).
        const QString path = url.host().isEmpty() ? url.toLocalFile() : url.path(QUrl::FullyDecoded);
        return path.isEmpty() ? QString() : QDir::cleanPath(path);
    }
    return QDir::cleanPath(QDir::isAbsolutePath(s) ? s : QDir::current().absoluteFilePath(s));
}

QVariantMap resolveLink(const QString &href, const QString &folder)
{
    QVariantMap result;
    const QString s = href.trimmed();
    result.insert(QStringLiteral("display"), s);
    if (s.isEmpty() || hasControl(s)) {
        result.insert(QStringLiteral("kind"), QStringLiteral("invalid"));
        return result;
    }
    if (s.startsWith(QLatin1Char('#'))) {
        result.insert(QStringLiteral("kind"), QStringLiteral("anchor"));
        result.insert(QStringLiteral("fragment"), QUrl::fromPercentEncoding(s.mid(1).toUtf8()));
        return result;
    }
    const QString scheme = schemeOf(s);
    if (!scheme.isEmpty()) {
        const QUrl url(s, QUrl::StrictMode);
        if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
            if (!url.isValid() || url.host().isEmpty()) {
                result.insert(QStringLiteral("kind"), QStringLiteral("invalid"));
                return result;
            }
            result.insert(QStringLiteral("kind"), QStringLiteral("external"));
            result.insert(QStringLiteral("url"), url.toString(QUrl::FullyEncoded));
            // Show the real host: user info ("https://bank@evil.example") is a classic disguise.
            result.insert(QStringLiteral("display"), url.toDisplayString());
            result.insert(QStringLiteral("host"), url.host());
            return result;
        }
        if (scheme == QLatin1String("mailto")) {
            if (!url.isValid() || url.path().isEmpty()) {
                result.insert(QStringLiteral("kind"), QStringLiteral("invalid"));
                return result;
            }
            result.insert(QStringLiteral("kind"), QStringLiteral("external"));
            result.insert(QStringLiteral("url"), url.toString(QUrl::FullyEncoded));
            result.insert(QStringLiteral("display"), url.path());
            return result;
        }
        if (scheme == QLatin1String("file")) {
            const QString path = localPath(s);
            if (path.isEmpty()) {
                result.insert(QStringLiteral("kind"), QStringLiteral("invalid"));
                return result;
            }
            return localTarget(path, QUrl(s).fragment(QUrl::FullyDecoded));
        }
        result.insert(QStringLiteral("kind"), QStringLiteral("unsupported")); // javascript:, data:, tel:, ...
        return result;
    }
    // A relative or absolute path, maybe with a fragment.
    QString path = s, fragment;
    const int hash = path.indexOf(QLatin1Char('#'));
    if (hash >= 0) {
        fragment = QUrl::fromPercentEncoding(path.mid(hash + 1).toUtf8());
        path.truncate(hash);
    }
    const int query = path.indexOf(QLatin1Char('?'));
    if (query >= 0)
        path.truncate(query);
    path = QUrl::fromPercentEncoding(path.toUtf8());
    if (path.isEmpty()) {
        result.insert(QStringLiteral("kind"), QStringLiteral("anchor"));
        result.insert(QStringLiteral("fragment"), fragment);
        return result;
    }
    if (folder.isEmpty()) {
        result.insert(QStringLiteral("kind"), QStringLiteral("invalid"));
        return result;
    }
    path = QDir::cleanPath(QDir::isAbsolutePath(path) ? path : QDir(folder).absoluteFilePath(path));
    return localTarget(path, fragment);
}

} // namespace Paths
