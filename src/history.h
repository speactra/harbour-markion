#ifndef MARKION_HISTORY_H
#define MARKION_HISTORY_H

#include <QAbstractListModel>
#include <QVariantMap>

// Recently opened documents with their reading positions, newest first.
// Stored as JSON in the app's own data folder (the only place Sailjail lets it write).
class History : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Roles { PathRole = Qt::UserRole + 1, NameRole, FolderRole, TitleRole, ExistsRole, OpenedRole };
    enum { MaxEntries = 50 };

    explicit History(const QString &file = QString(), QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return m_entries.size(); }

    Q_INVOKABLE void touch(const QString &path, const QString &title);
    Q_INVOKABLE void setPosition(const QString &path, int block, qreal offset, bool sourceMode);
    // {block, offset, sourceMode}, or an empty map when nothing is stored.
    Q_INVOKABLE QVariantMap position(const QString &path) const;
    Q_INVOKABLE void remove(int row);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void refresh();  // checks again which files still exist

signals:
    void countChanged();

private:
    struct Entry {
        QString path, title;
        qint64 opened = 0;
        int block = -1;
        qreal offset = 0;
        bool sourceMode = false;
        bool exists = true;
    };
    int find(const QString &path) const;
    void load();
    void save() const;
    QString m_file;
    QVector<Entry> m_entries;
};

#endif
