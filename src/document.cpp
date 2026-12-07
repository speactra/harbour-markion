#include "document.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextCodec>
#include <QtConcurrent/QtConcurrentRun>

using namespace Markdown;

namespace {
enum LoadError { NoError, NotFound, IsFolder, NotReadable, TooLarge, NotText, ReadFailed, NotLocal };

const char *const typeNames[] = { "paragraph", "heading", "code", "rule", "table", "image", "source" };

// Runs in a worker thread: everything here is plain data.
MarkdownDocument::Loaded readAndParse(const QString &path)
{
    MarkdownDocument::Loaded r;
    r.path = path;
    const QFileInfo info(path);
    if (!info.exists()) { r.error = NotFound; return r; }
    if (info.isDir()) { r.error = IsFolder; return r; }
    if (!info.isReadable()) { r.error = NotReadable; return r; }
    if (info.size() > MarkdownDocument::MaxFileSize) { r.error = TooLarge; return r; }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        r.error = file.error() == QFileDevice::PermissionsError ? NotReadable : ReadFailed;
        return r;
    }
    const QByteArray data = file.read(MarkdownDocument::MaxFileSize + 1);
    if (file.error() != QFileDevice::NoError) { r.error = ReadFailed; return r; }
    if (data.size() > MarkdownDocument::MaxFileSize) { r.error = TooLarge; return r; }

    QTextCodec *bom = QTextCodec::codecForUtfText(data, nullptr);
    if (bom) {
        r.text = bom->toUnicode(data);
    } else {
        if (data.left(65536).contains('\0')) { r.error = NotText; return r; }
        QTextCodec::ConverterState state;
        r.text = QTextCodec::codecForName("UTF-8")->toUnicode(data.constData(), data.size(), &state);
        if (state.invalidChars > 0) {
            // Not UTF-8: older documents are usually Windows-1252 (a superset of Latin-1 for text).
            QTextCodec *legacy = QTextCodec::codecForName("windows-1252");
            r.text = legacy ? legacy->toUnicode(data) : QString::fromLatin1(data);
            r.converted = true;
        }
    }
    if (r.text.startsWith(QChar(0xfeff)))
        r.text.remove(0, 1);
    r.text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    r.doc = parse(r.text, info.absolutePath());
    r.source = sourceView(r.text);
    return r;
}
} // namespace

BlockModel::BlockModel(QObject *parent) : QAbstractListModel(parent)
{
    m_firstMatch.fill(0, 1);
}

int BlockModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_blocks.size();
}

QHash<int, QByteArray> BlockModel::roleNames() const
{
    QHash<int, QByteArray> r;
    r[TypeRole] = "type"; r[HtmlRole] = "html"; r[PlainRole] = "plain"; r[LevelRole] = "level";
    r[QuoteDepthRole] = "quoteDepth"; r[ListDepthRole] = "listDepth"; r[MarkerRole] = "marker";
    r[TaskRole] = "task"; r[LanguageRole] = "language"; r[RowsRole] = "rows"; r[ColumnsRole] = "columns";
    r[AnchorRole] = "anchor"; r[ImageUrlRole] = "imageUrl"; r[ImageAltRole] = "imageAlt";
    r[ImageStateRole] = "imageState"; r[ImageTargetRole] = "imageTarget"; r[ImageLinkRole] = "imageLink";
    r[ContinuedRole] = "continued"; r[WrapRole] = "wrapLines"; r[HasMatchRole] = "hasMatch";
    return r;
}

QVector<Range> BlockModel::ranges(int block, int cell, int *current) const
{
    QVector<Range> out;
    *current = -1;
    if (block < 0 || block + 1 >= m_firstMatch.size())
        return out;
    for (int i = m_firstMatch.at(block); i < m_firstMatch.at(block + 1); ++i) {
        const Match &m = m_matches.at(i);
        if (m.cell != cell)
            continue;
        if (i == m_current)
            *current = out.size();
        out.append(Range(m.start, m.end));
    }
    return out;
}

QVariant BlockModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_blocks.size())
        return QVariant();
    const int row = index.row();
    const Block &b = m_blocks.at(row);
    switch (role) {
    case TypeRole: return QString::fromLatin1(typeNames[b.type]);
    case HtmlRole: {
        if (b.type == Table || b.type == Rule || b.type == Image)
            return QString();
        int current = -1;
        const QVector<Range> r = ranges(row, -1, &current);
        return toHtml(b.text, r, current, m_colors, b.type == CodeBlock || b.type == Source);
    }
    case PlainRole: return b.type == Image ? b.imageAlt : b.text.plain;
    case LevelRole: return b.level;
    case QuoteDepthRole: return b.quoteDepth;
    case ListDepthRole: return b.listDepth;
    case MarkerRole: return b.marker;
    case TaskRole: return b.task;
    case LanguageRole: return b.language;
    case RowsRole: {
        QVariantList rows;
        int cellIndex = 0;
        for (const QVector<Cell> &cells : b.rows) {
            QVariantList list;
            for (const Cell &c : cells) {
                int current = -1;
                const QVector<Range> r = ranges(row, cellIndex++, &current);
                QVariantMap m;
                m.insert(QStringLiteral("html"), toHtml(c.text, r, current, m_colors, false));
                m.insert(QStringLiteral("plain"), c.text.plain);
                m.insert(QStringLiteral("header"), c.header);
                m.insert(QStringLiteral("align"), c.align == AlignRight ? QStringLiteral("right")
                                                  : c.align == AlignCenter ? QStringLiteral("center") : QStringLiteral("left"));
                list.append(m);
            }
            rows.append(QVariant(list));
        }
        return rows;
    }
    case ColumnsRole: return b.columns;
    case AnchorRole: return b.anchor;
    case ImageUrlRole: return b.imageUrl;
    case ImageAltRole: return b.imageAlt;
    case ImageStateRole: return b.imageState;
    case ImageTargetRole: return b.imageTarget;
    case ImageLinkRole: return b.imageLink;
    case ContinuedRole: return b.continued;
    case WrapRole: {
        // A code line too long for one sideways-scrolling line wraps instead.
        if (b.type != CodeBlock)
            return false;
        int run = 0;
        for (const QChar ch : b.text.plain) {
            run = ch == QLatin1Char('\n') ? 0 : run + 1;
            if (run > SourceChunkChars)
                return true;
        }
        return false;
    }
    case HasMatchRole:
        return row + 1 < m_firstMatch.size() && m_firstMatch.at(row + 1) > m_firstMatch.at(row);
    default: return QVariant();
    }
}

void BlockModel::setBlocks(const QVector<Block> &blocks)
{
    beginResetModel();
    m_blocks = blocks;
    m_matches.clear();
    m_firstMatch.fill(0, m_blocks.size() + 1);
    m_current = -1;
    endResetModel();
    emit countChanged();
}

void BlockModel::setColors(const Colors &colors)
{
    m_colors = colors;
    if (!m_blocks.isEmpty())
        emit dataChanged(index(0), index(m_blocks.size() - 1), { HtmlRole, RowsRole });
}

int BlockModel::search(const QString &text)
{
    const QVector<Match> old = m_matches;
    m_matches.clear();
    m_current = -1;
    m_firstMatch.fill(0, m_blocks.size() + 1);
    enum { MaxMatches = 10000 };
    if (!text.isEmpty()) {
        auto scan = [&](int block, int cell, const QString &plain) {
            int from = 0;
            while (m_matches.size() < MaxMatches) {
                const int at = plain.indexOf(text, from, Qt::CaseInsensitive);
                if (at < 0)
                    break;
                m_matches.append(Match{ block, cell, at, at + text.size() });
                from = at + text.size();
            }
        };
        for (int i = 0; i < m_blocks.size(); ++i) {
            m_firstMatch[i] = m_matches.size();
            const Block &b = m_blocks.at(i);
            if (b.type == Table) {
                int cell = 0;
                for (const QVector<Cell> &cells : b.rows)
                    for (const Cell &c : cells)
                        scan(i, cell++, c.text.plain);
            } else if (b.type != Image && b.type != Rule) {
                scan(i, -1, b.text.plain);
            }
        }
    }
    m_firstMatch[m_blocks.size()] = m_matches.size();
    // Only the blocks that had or have matches change.
    QVector<bool> touched(m_blocks.size(), false);
    for (const Match &m : old) touched[m.block] = true;
    for (const Match &m : m_matches) touched[m.block] = true;
    for (int i = 0; i < touched.size(); ++i)
        if (touched.at(i))
            refresh(i);
    return m_matches.size();
}

void BlockModel::refresh(int block)
{
    if (block >= 0 && block < m_blocks.size())
        emit dataChanged(index(block), index(block), { HtmlRole, RowsRole, HasMatchRole });
}

void BlockModel::setCurrent(int match)
{
    if (match < -1 || match >= m_matches.size() || match == m_current)
        return;
    const int oldBlock = m_current >= 0 ? m_matches.at(m_current).block : -1;
    m_current = match;
    const int newBlock = m_current >= 0 ? m_matches.at(m_current).block : -1;
    refresh(oldBlock);
    if (newBlock != oldBlock)
        refresh(newBlock);
}

QString BlockModel::copyText(int row) const
{
    if (row < 0 || row >= m_blocks.size())
        return QString();
    const Block &b = m_blocks.at(row);
    if (b.type == Table) {
        QStringList lines;
        for (const QVector<Cell> &cells : b.rows) {
            QStringList list;
            for (const Cell &c : cells)
                list.append(c.text.plain);
            lines.append(list.join(QLatin1Char('\t')));
        }
        return lines.join(QLatin1Char('\n'));
    }
    if (b.type == Image)
        return b.imageAlt;
    if (b.type != CodeBlock && b.type != Paragraph)
        return b.text.plain;
    // A block split into parts is copied whole.
    int first = row;
    while (first > 0 && m_blocks.at(first).continued)
        --first;
    QString text = m_blocks.at(first).text.plain;
    for (int i = first + 1; i < m_blocks.size() && m_blocks.at(i).continued; ++i)
        text += (b.type == CodeBlock ? QStringLiteral("\n") : QString()) + m_blocks.at(i).text.plain;
    return text;
}

QString BlockModel::copyRange(int first, int last) const
{
    if (m_blocks.isEmpty())
        return QString();
    if (first > last)
        qSwap(first, last);
    first = qBound(0, first, m_blocks.size() - 1);
    last = qBound(0, last, m_blocks.size() - 1);
    // A block split into parts is copied whole.
    while (first > 0 && m_blocks.at(first).continued)
        --first;
    while (last + 1 < m_blocks.size() && m_blocks.at(last + 1).continued)
        ++last;

    QString out;
    const Block *previous = nullptr;
    for (int row = first; row <= last; ++row) {
        const Block &b = m_blocks.at(row);
        if (b.continued)
            continue; // already part of copyText() of its first part
        if (b.type == Rule) {
            previous = &b;
            continue;
        }
        QString text = copyText(row);
        if (b.type == Image && text.isEmpty())
            continue;
        // Keep what the eye sees left of the text: list markers, check boxes and quote marks.
        QString prefix = QString(qMax(0, b.listDepth - 1) * 2, QLatin1Char(' '));
        if (b.task >= 0)
            prefix += b.task == 1 ? QStringLiteral("[x] ") : QStringLiteral("[ ] ");
        else if (!b.marker.isEmpty())
            prefix += b.marker + QLatin1Char(' ');
        else if (b.listDepth > 0)
            prefix += QStringLiteral("  "); // a later paragraph of a list item
        if (b.quoteDepth > 0)
            prefix = QString(b.quoteDepth, QLatin1Char('>')) + QLatin1Char(' ') + prefix;
        if (!prefix.isEmpty())
            text = prefix + text.replace(QLatin1Char('\n'), QLatin1Char('\n') + QString(prefix.size(), QLatin1Char(' ')));
        if (previous) {
            // Source chunks are consecutive lines; list items follow each other on their own lines.
            const bool tight = (b.type == Source && previous->type == Source)
                               || (b.listDepth > 0 && previous->listDepth > 0 && b.type == Paragraph && previous->type == Paragraph);
            out += tight ? QStringLiteral("\n") : QStringLiteral("\n\n");
        }
        out += text;
        previous = &b;
    }
    return out;
}

MarkdownDocument::MarkdownDocument(QObject *parent) : QObject(parent)
{
}

MarkdownDocument::~MarkdownDocument()
{
    if (m_watcher) {
        // The parse cannot be interrupted; let it finish in the pool without us.
        m_watcher->disconnect(this);
    }
}

QString MarkdownDocument::fileName() const
{
    return QFileInfo(m_path).fileName();
}

QString MarkdownDocument::folder() const
{
    return m_path.isEmpty() ? QString() : QFileInfo(m_path).absolutePath();
}

void MarkdownDocument::setStatus(int status, const QString &error)
{
    m_status = status;
    m_error = error;
    emit statusChanged();
}

void MarkdownDocument::load(const QString &input)
{
    const QString path = Paths::localPath(input);
    if (path != m_path) {
        m_path = path;
        emit pathChanged();
    }
    if (path.isEmpty()) {
        setStatus(Error, tr("Only local files can be opened."));
        return;
    }
    reload();
}

void MarkdownDocument::reload()
{
    if (m_path.isEmpty())
        return;
    if (m_watcher) {
        m_watcher->disconnect(this);
        m_watcher->deleteLater(); // a running parse finishes in the background and is dropped
    }
    m_watcher = new QFutureWatcher<Loaded>(this);
    connect(m_watcher, &QFutureWatcher<Loaded>::finished, this, &MarkdownDocument::finished);
    setStatus(Loading);
    m_watcher->setFuture(QtConcurrent::run(readAndParse, m_path));
}

void MarkdownDocument::finished()
{
    QFutureWatcher<Loaded> *watcher = m_watcher;
    m_watcher = nullptr;
    if (!watcher)
        return;
    Loaded r = watcher->result();
    watcher->deleteLater();
    if (r.error != NoError) {
        QString message;
        switch (r.error) {
        case NotFound:
            message = tr("The file does not exist, or Markion is not allowed to open files in this location. "
                         "Markion can read files in your Documents and Downloads folders and on memory cards.");
            break;
        case IsFolder: message = tr("This is a folder, not a file."); break;
        case NotReadable: message = tr("Markion does not have permission to read this file."); break;
        case TooLarge: message = tr("The file is too large (over %1 MB).").arg(MaxFileSize / (1024 * 1024)); break;
        case NotText: message = tr("This is not a text file."); break;
        default: message = tr("The file could not be read."); break;
        }
        m_blocks.setBlocks(QVector<Block>());
        m_source.setBlocks(QVector<Block>());
        m_text.clear();
        m_links.clear();
        m_headings.clear();
        m_toc.clear();
        m_title.clear();
        emit loadedChanged();
        setStatus(Error, message);
        return;
    }
    m_text = r.text;
    m_empty = r.text.trimmed().isEmpty();
    m_formatted = r.doc.fallbackReason.isEmpty();
    QStringList notices;
    if (!m_formatted)
        notices.append(tr("This document is too complex to format. It is shown as plain Markdown."));
    if (r.converted)
        notices.append(tr("The file is not UTF-8. It was read as Windows-1252 (Western European)."));
    m_notice = notices.join(QLatin1Char(' '));
    m_title = r.doc.title;
    m_links = r.doc.links;
    m_toc = r.doc.headings;
    m_headings.clear();
    for (const TocEntry &h : m_toc) {
        QVariantMap m;
        m.insert(QStringLiteral("level"), h.level);
        m.insert(QStringLiteral("title"), h.title);
        m.insert(QStringLiteral("anchor"), h.anchor);
        m.insert(QStringLiteral("block"), h.block);
        m_headings.append(m);
    }
    applyColors();
    m_blocks.setBlocks(r.doc.blocks);
    m_source.setBlocks(r.source.blocks);
    if (!m_formatted && !m_sourceMode) {
        m_sourceMode = true;
        emit sourceModeChanged();
    }
    if (!m_searchText.isEmpty())
        active().search(m_searchText);
    emit loadedChanged();
    emit searchChanged();
    setStatus(Ready);
}

void MarkdownDocument::applyColors()
{
    auto css = [](const QColor &c) { return c.isValid() ? c.name(QColor::HexRgb) : QStringLiteral("#888888"); };
    Colors colors;
    colors.link = css(m_linkColor);
    colors.code = css(m_codeColor);
    colors.match = css(m_matchColor);
    colors.currentMatch = css(m_currentMatchColor);
    colors.matchText = css(m_matchTextColor);
    m_blocks.setColors(colors);
    m_source.setColors(colors);
    emit colorsChanged();
}

void MarkdownDocument::setSourceMode(bool on)
{
    if (!m_formatted)
        on = true;
    if (on == m_sourceMode)
        return;
    active().search(QString());
    m_sourceMode = on;
    if (!m_searchText.isEmpty())
        active().search(m_searchText);
    emit sourceModeChanged();
    emit searchChanged();
}

void MarkdownDocument::setSearchText(const QString &text)
{
    if (text == m_searchText)
        return;
    m_searchText = text;
    active().search(text);
    emit searchChanged();
}

int MarkdownDocument::matchBlock() const
{
    const int c = active().current();
    return c >= 0 ? active().matches().at(c).block : -1;
}

int MarkdownDocument::nextMatch()
{
    const int n = active().matches().size();
    if (n == 0)
        return -1;
    active().setCurrent((active().current() + 1) % n);
    emit searchChanged();
    return matchBlock();
}

int MarkdownDocument::previousMatch()
{
    const int n = active().matches().size();
    if (n == 0)
        return -1;
    const int c = active().current();
    active().setCurrent(c <= 0 ? n - 1 : c - 1);
    emit searchChanged();
    return matchBlock();
}

int MarkdownDocument::firstMatchFrom(int block)
{
    const QVector<BlockModel::Match> &m = active().matches();
    if (m.isEmpty())
        return -1;
    int pick = 0;
    for (int i = 0; i < m.size(); ++i) {
        if (m.at(i).block >= block) {
            pick = i;
            break;
        }
    }
    active().setCurrent(pick);
    emit searchChanged();
    return matchBlock();
}

QVariantMap MarkdownDocument::resolveLink(const QString &token) const
{
    // Text links carry "L<index>" into the document's own link table, never the destination itself.
    if (!token.startsWith(QLatin1Char('L')))
        return QVariantMap{ { QStringLiteral("kind"), QStringLiteral("invalid") } };
    bool ok = false;
    const int index = token.mid(1).toInt(&ok);
    return ok ? resolveLinkIndex(index) : QVariantMap{ { QStringLiteral("kind"), QStringLiteral("invalid") } };
}

QVariantMap MarkdownDocument::resolveLinkIndex(int index) const
{
    if (index < 0 || index >= m_links.size())
        return QVariantMap{ { QStringLiteral("kind"), QStringLiteral("invalid") } };
    return resolveHref(m_links.at(index));
}

QVariantMap MarkdownDocument::resolveHref(const QString &href) const
{
    QVariantMap result = Paths::resolveLink(href, folder());
    if (result.value(QStringLiteral("kind")).toString() == QLatin1String("document")
        && QFileInfo(result.value(QStringLiteral("path")).toString()) == QFileInfo(m_path)) {
        result.insert(QStringLiteral("kind"), QStringLiteral("anchor")); // a link into this same file
    }
    if (result.value(QStringLiteral("kind")).toString() == QLatin1String("anchor"))
        result.insert(QStringLiteral("block"), blockForAnchor(result.value(QStringLiteral("fragment")).toString()));
    return result;
}

int MarkdownDocument::blockForAnchor(const QString &fragment) const
{
    if (fragment.isEmpty())
        return 0;
    const QString wanted = fragment.toLower();
    const QString asSlug = slug(fragment);
    for (const TocEntry &h : m_toc)
        if (h.anchor == wanted)
            return h.block;
    for (const TocEntry &h : m_toc)
        if (h.anchor == asSlug)
            return h.block;
    return -1;
}

QString MarkdownDocument::copyText(int row) const
{
    return active().copyText(row);
}

QString MarkdownDocument::copyRange(int first, int last) const
{
    return active().copyRange(first, last);
}
