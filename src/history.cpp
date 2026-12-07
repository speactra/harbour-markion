#include "history.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

History::History(const QString &file, QObject *parent)
    : QAbstractListModel(parent)
    , m_file(file.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/history.json") : file)
{
    load();
}

int History::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QHash<int, QByteArray> History::roleNames() const
{
    QHash<int, QByteArray> r;
    r[PathRole] = "path"; r[NameRole] = "name"; r[FolderRole] = "folder";
    r[TitleRole] = "title"; r[ExistsRole] = "exists"; r[OpenedRole] = "opened";
    return r;
}

QVariant History::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_entries.size())
        return QVariant();
    const Entry &e = m_entries.at(index.row());
    switch (role) {
    case PathRole: return e.path;
    case NameRole: return QFileInfo(e.path).fileName();
    case FolderRole: {
        // The home folder is shown as "~" to keep the line short.
        QString folder = QFileInfo(e.path).absolutePath();
        const QString home = QDir::homePath();
        if (folder == home || folder.startsWith(home + QLatin1Char('/')))
            folder = QLatin1Char('~') + folder.mid(home.size());
        return folder;
    }
    case TitleRole: return e.title;
    case ExistsRole: return e.exists;
    case OpenedRole: return QDateTime::fromMSecsSinceEpoch(e.opened);
    default: return QVariant();
    }
}

int History::find(const QString &path) const
{
    for (int i = 0; i < m_entries.size(); ++i)
        if (m_entries.at(i).path == path)
            return i;
    return -1;
}

void History::touch(const QString &path, const QString &title)
{
    if (path.isEmpty())
        return;
    Entry e;
    const int at = find(path);
    if (at >= 0) {
        e = m_entries.at(at);
        beginRemoveRows(QModelIndex(), at, at);
        m_entries.remove(at);
        endRemoveRows();
    }
    e.path = path;
    e.title = title;
    e.opened = QDateTime::currentMSecsSinceEpoch();
    e.exists = true;
    beginInsertRows(QModelIndex(), 0, 0);
    m_entries.prepend(e);
    endInsertRows();
    if (m_entries.size() > MaxEntries) {
        beginRemoveRows(QModelIndex(), MaxEntries, m_entries.size() - 1);
        m_entries.resize(MaxEntries);
        endRemoveRows();
    }
    emit countChanged();
    save();
}

void History::setPosition(const QString &path, int block, qreal offset, bool sourceMode)
{
    const int at = find(path);
    if (at < 0)
        return;
    Entry &e = m_entries[at];
    if (e.block == block && qFuzzyCompare(1 + e.offset, 1 + offset) && e.sourceMode == sourceMode)
        return;
    e.block = block;
    e.offset = offset;
    e.sourceMode = sourceMode;
    save();
}

QVariantMap History::position(const QString &path) const
{
    const int at = find(path);
    if (at < 0 || m_entries.at(at).block < 0)
        return QVariantMap();
    const Entry &e = m_entries.at(at);
    return QVariantMap{ { QStringLiteral("block"), e.block }, { QStringLiteral("offset"), e.offset },
                        { QStringLiteral("sourceMode"), e.sourceMode } };
}

void History::remove(int row)
{
    if (row < 0 || row >= m_entries.size())
        return;
    beginRemoveRows(QModelIndex(), row, row);
    m_entries.remove(row);
    endRemoveRows();
    emit countChanged();
    save();
}

void History::clear()
{
    beginResetModel();
    m_entries.clear();
    endResetModel();
    emit countChanged();
    save();
}

void History::refresh()
{
    for (int i = 0; i < m_entries.size(); ++i) {
        const bool exists = QFileInfo(m_entries.at(i).path).isFile();
        if (exists != m_entries.at(i).exists) {
            m_entries[i].exists = exists;
            emit dataChanged(index(i), index(i), { ExistsRole });
        }
    }
}

void History::load()
{
    QFile file(m_file);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonArray list = QJsonDocument::fromJson(file.read(4 * 1024 * 1024)).array();
    for (const QJsonValue &v : list) {
        const QJsonObject o = v.toObject();
        Entry e;
        e.path = o.value(QStringLiteral("path")).toString();
        if (e.path.isEmpty() || !QDir::isAbsolutePath(e.path) || find(e.path) >= 0)
            continue;
        e.title = o.value(QStringLiteral("title")).toString();
        e.opened = qint64(o.value(QStringLiteral("opened")).toDouble());
        e.block = o.value(QStringLiteral("block")).toInt(-1);
        e.offset = o.value(QStringLiteral("offset")).toDouble();
        e.sourceMode = o.value(QStringLiteral("sourceMode")).toBool();
        e.exists = QFileInfo(e.path).isFile();
        m_entries.append(e);
        if (m_entries.size() >= MaxEntries)
            break;
    }
}

void History::save() const
{
    QJsonArray list;
    for (const Entry &e : m_entries) {
        QJsonObject o;
        o.insert(QStringLiteral("path"), e.path);
        o.insert(QStringLiteral("title"), e.title);
        o.insert(QStringLiteral("opened"), double(e.opened));
        o.insert(QStringLiteral("block"), e.block);
        o.insert(QStringLiteral("offset"), e.offset);
        o.insert(QStringLiteral("sourceMode"), e.sourceMode);
        list.append(o);
    }
    QDir().mkpath(QFileInfo(m_file).absolutePath());
    QSaveFile file(m_file);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(list).toJson(QJsonDocument::Compact));
    file.commit();
}
