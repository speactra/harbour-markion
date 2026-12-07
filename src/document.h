#ifndef MARKION_DOCUMENT_H
#define MARKION_DOCUMENT_H

#include "markdown.h"

#include <QAbstractListModel>
#include <QColor>
#include <QFutureWatcher>
#include <QVariantList>

// The blocks of one view (formatted or source) for a SilicaListView, with in-document search.
class BlockModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
    enum Roles {
        TypeRole = Qt::UserRole + 1, HtmlRole, PlainRole, LevelRole, QuoteDepthRole, ListDepthRole,
        MarkerRole, TaskRole, LanguageRole, RowsRole, ColumnsRole, AnchorRole, ImageUrlRole, ImageAltRole,
        ImageStateRole, ImageTargetRole, ImageLinkRole, ContinuedRole, WrapRole, HasMatchRole
    };
    struct Match { int block; int cell; int start; int end; };

    explicit BlockModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return m_blocks.size(); }

    void setBlocks(const QVector<Markdown::Block> &blocks);
    const QVector<Markdown::Block> &blocks() const { return m_blocks; }
    void setColors(const Markdown::Colors &colors);

    int search(const QString &text);  // returns the number of matches
    void setCurrent(int match);
    int current() const { return m_current; }
    const QVector<Match> &matches() const { return m_matches; }

    QString copyText(int row) const;  // a block as plain text (a whole code block, a table as tab-separated rows)
    QString copyRange(int first, int last) const;  // blocks first..last as readable plain text

signals:
    void countChanged();

private:
    QVector<Markdown::Range> ranges(int block, int cell, int *current) const;
    void refresh(int block);
    QVector<Markdown::Block> m_blocks;
    QVector<Match> m_matches;
    QVector<int> m_firstMatch; // per block: index of its first match; size blocks + 1
    int m_current = -1;
    Markdown::Colors m_colors;
};

class MarkdownDocument : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path NOTIFY pathChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY pathChanged)
    Q_PROPERTY(QString folder READ folder NOTIFY pathChanged)
    Q_PROPERTY(QString title READ title NOTIFY loadedChanged)
    Q_PROPERTY(int status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY statusChanged)
    Q_PROPERTY(bool empty READ empty NOTIFY loadedChanged)
    Q_PROPERTY(bool formattedAvailable READ formattedAvailable NOTIFY loadedChanged)
    Q_PROPERTY(QString notice READ notice NOTIFY loadedChanged)
    Q_PROPERTY(QObject *blocks READ blocks CONSTANT)
    Q_PROPERTY(QObject *sourceBlocks READ sourceBlocks CONSTANT)
    Q_PROPERTY(QVariantList headings READ headings NOTIFY loadedChanged)
    Q_PROPERTY(bool sourceMode READ sourceMode WRITE setSourceMode NOTIFY sourceModeChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchChanged)
    Q_PROPERTY(int matchCount READ matchCount NOTIFY searchChanged)
    Q_PROPERTY(int currentMatch READ currentMatch NOTIFY searchChanged)
    Q_PROPERTY(QColor linkColor READ linkColor WRITE setLinkColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor codeColor READ codeColor WRITE setCodeColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor matchColor READ matchColor WRITE setMatchColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor currentMatchColor READ currentMatchColor WRITE setCurrentMatchColor NOTIFY colorsChanged)
    Q_PROPERTY(QColor matchTextColor READ matchTextColor WRITE setMatchTextColor NOTIFY colorsChanged)
public:
    enum Status { Null, Loading, Ready, Error };
    Q_ENUM(Status)
    enum Limits { MaxFileSize = 16 * 1024 * 1024 };

    explicit MarkdownDocument(QObject *parent = nullptr);
    ~MarkdownDocument() override;

    QString path() const { return m_path; }
    QString fileName() const;
    QString folder() const;
    QString title() const { return m_title; }
    int status() const { return m_status; }
    QString errorString() const { return m_error; }
    bool empty() const { return m_empty; }
    bool formattedAvailable() const { return m_formatted; }
    QString notice() const { return m_notice; }
    QObject *blocks() { return &m_blocks; }
    QObject *sourceBlocks() { return &m_source; }
    QVariantList headings() const { return m_headings; }
    bool sourceMode() const { return m_sourceMode; }
    void setSourceMode(bool on);
    QString searchText() const { return m_searchText; }
    void setSearchText(const QString &text);
    int matchCount() const { return active().matches().size(); }
    int currentMatch() const { return active().current(); }
    QColor linkColor() const { return m_linkColor; }
    void setLinkColor(const QColor &c) { m_linkColor = c; applyColors(); }
    QColor codeColor() const { return m_codeColor; }
    void setCodeColor(const QColor &c) { m_codeColor = c; applyColors(); }
    QColor matchColor() const { return m_matchColor; }
    void setMatchColor(const QColor &c) { m_matchColor = c; applyColors(); }
    QColor currentMatchColor() const { return m_currentMatchColor; }
    void setCurrentMatchColor(const QColor &c) { m_currentMatchColor = c; applyColors(); }
    QColor matchTextColor() const { return m_matchTextColor; }
    void setMatchTextColor(const QColor &c) { m_matchTextColor = c; applyColors(); }

    Q_INVOKABLE void load(const QString &input);
    Q_INVOKABLE void reload();
    // Moves to the next/previous match and returns its block (-1 if there are no matches).
    Q_INVOKABLE int nextMatch();
    Q_INVOKABLE int previousMatch();
    Q_INVOKABLE int matchBlock() const;
    // Selects the first match at or after block (search starts where the reader is).
    Q_INVOKABLE int firstMatchFrom(int block);
    Q_INVOKABLE QVariantMap resolveLink(const QString &token) const;
    Q_INVOKABLE QVariantMap resolveLinkIndex(int index) const;
    Q_INVOKABLE QVariantMap resolveHref(const QString &href) const;
    Q_INVOKABLE int blockForAnchor(const QString &fragment) const;
    Q_INVOKABLE QString copyText(int row) const;
    Q_INVOKABLE QString copyRange(int first, int last) const;
    Q_INVOKABLE QString sourceText() const { return m_text; }

    struct Loaded {
        int error = 0;
        QString path, text;
        Markdown::Document doc, source;
        bool converted = false;
    };

signals:
    void pathChanged();
    void statusChanged();
    void loadedChanged();
    void sourceModeChanged();
    void searchChanged();
    void colorsChanged();

private:
    void finished();
    void applyColors();
    const BlockModel &active() const { return m_sourceMode ? m_source : m_blocks; }
    BlockModel &active() { return m_sourceMode ? m_source : m_blocks; }
    void setStatus(int status, const QString &error = QString());

    QString m_path, m_title, m_error, m_text, m_notice, m_searchText;
    int m_status = Null;
    bool m_empty = false, m_formatted = true, m_sourceMode = false;
    QStringList m_links;
    QVariantList m_headings;
    QVector<Markdown::TocEntry> m_toc;
    BlockModel m_blocks, m_source;
    QFutureWatcher<Loaded> *m_watcher = nullptr;
    QColor m_linkColor, m_codeColor, m_matchColor, m_currentMatchColor, m_matchTextColor;
};

#endif
