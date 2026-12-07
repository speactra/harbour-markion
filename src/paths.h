#ifndef MARKION_PATHS_H
#define MARKION_PATHS_H

#include <QString>
#include <QVariantMap>

// Validation of what documents and other apps hand us. Nothing here opens, runs or fetches anything.
namespace Paths {

// A local file path from a command line argument, a file:// URI or a D-Bus request.
// Returns an absolute, cleaned path, or an empty string for anything that is not a local file.
QString localPath(const QString &input);

// Classifies a link destination found in a document located in folder.
// Result keys: kind = anchor | document | external | file | missing | unsupported | invalid,
// plus path, fragment, url and display as relevant.
QVariantMap resolveLink(const QString &href, const QString &folder);

} // namespace Paths

#endif
