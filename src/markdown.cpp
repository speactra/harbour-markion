#include "markdown.h"
#include "md4c.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QUrl>

extern "C" {
#include "entity.h"
}

namespace Markdown {

void Segment::append(const QString &text, quint8 style, int link)
{
    if (text.isEmpty())
        return;
    plain += text;
    if (!runs.isEmpty()) {
        Run &last = runs.last();
        if (last.style == style && last.link == link) {
            last.text += text;
            return;
        }
    }
    Run run;
    run.text = text;
    run.style = style;
    run.link = link;
    runs.append(run);
}

namespace {

// Entity and attribute decoding.
QString scalar(uint cp)
{
    if (cp == 0 || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
        cp = 0xfffd;
    return QString::fromUcs4(&cp, 1);
}

QString decodeEntity(const QByteArray &v)
{
    if (v.startsWith("&#")) {
        const bool hex = v.size() > 3 && (v[2] == 'x' || v[2] == 'X');
        bool ok = false;
        const uint cp = v.mid(hex ? 3 : 2, v.size() - (hex ? 4 : 3)).toUInt(&ok, hex ? 16 : 10);
        return scalar(ok ? cp : 0xfffd);
    }
    const ENTITY *e = entity_lookup(v.constData(), size_t(v.size()));
    if (!e)
        return QString::fromUtf8(v);
    return scalar(e->codepoints[0]) + (e->codepoints[1] ? scalar(e->codepoints[1]) : QString());
}

QString attribute(const MD_ATTRIBUTE &a)
{
    QString result;
    for (int i = 0; a.size && a.substr_offsets[i] < a.size; ++i) {
        const int start = int(a.substr_offsets[i]);
        const QByteArray part(a.text + start, int(a.substr_offsets[i + 1]) - start);
        result += a.substr_types[i] == MD_TEXT_ENTITY ? decodeEntity(part)
                : a.substr_types[i] == MD_TEXT_NULLCHAR ? scalar(0) : QString::fromUtf8(part);
    }
    return result;
}

const char *const imageSuffixes[] = { "png", "jpg", "jpeg", "gif", "svg", "webp", "bmp" };

void resolveImage(Block &b, const QString &src, const QString &baseDir)
{
    b.type = Image;
    b.imageTarget = src;
    const QString trimmed = src.trimmed();
    if (trimmed.isEmpty()) {
        b.imageState = ImageMissing;
        return;
    }
    const int colon = trimmed.indexOf(QLatin1Char(':'));
    const int slash = trimmed.indexOf(QLatin1Char('/'));
    const bool hasScheme = colon > 1 && (slash < 0 || colon < slash);
    QString path;
    if (hasScheme) {
        const QUrl url(trimmed);
        const QString scheme = url.scheme().toLower();
        if (scheme == QLatin1String("http") || scheme == QLatin1String("https")) {
            b.imageState = ImageRemote; // never fetched automatically
            return;
        }
        if (scheme != QLatin1String("file") || !url.isValid()) {
            b.imageState = ImageUnsupported; // data:, ftp: and anything else
            return;
        }
        path = url.toLocalFile();
    } else {
        path = trimmed;
        for (const QChar stop : { QLatin1Char('?'), QLatin1Char('#') }) {
            const int cut = path.indexOf(stop);
            if (cut >= 0)
                path.truncate(cut);
        }
        path = QUrl::fromPercentEncoding(path.toUtf8());
        if (!QDir::isAbsolutePath(path))
            path = QDir(baseDir).absoluteFilePath(path);
    }
    path = QDir::cleanPath(path);
    b.imageTarget = path;
    const QFileInfo info(path);
    bool known = false;
    for (const char *suffix : imageSuffixes)
        known = known || info.suffix().compare(QLatin1String(suffix), Qt::CaseInsensitive) == 0;
    if (!known) {
        b.imageState = ImageUnsupported;
        return;
    }
    if (baseDir.isEmpty() || !info.isFile() || !info.isReadable()) {
        b.imageState = ImageMissing;
        return;
    }
    b.imageState = ImageLocal;
    b.imageUrl = QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded); // '#', '%' and spaces survive
}

QVector<Segment> splitSegment(const Segment &seg, int limit)
{
    QVector<Segment> out;
    Segment cur;
    for (const Run &r : seg.runs) {
        QString t = r.text;
        while (!t.isEmpty()) {
            const int room = limit - cur.plain.size();
            if (t.size() <= room) {
                cur.append(t, r.style, r.link);
                break;
            }
            int cut = 0;
            for (int i = room; i > 0 && i > room - 200; --i) {
                if (t.at(i - 1).isSpace()) {
                    cut = i;
                    break;
                }
            }
            if (cut == 0 && !cur.plain.isEmpty() && room < limit / 4) {
                out.append(cur); // start the run in a fresh block instead of breaking a word
                cur = Segment();
                continue;
            }
            if (cut == 0)
                cut = room;
            if (cut > 0 && cut < t.size() && t.at(cut - 1).isHighSurrogate())
                --cut;
            if (cut <= 0)
                cut = qMin(t.size(), 2);
            cur.append(t.left(cut), r.style, r.link);
            t = t.mid(cut);
            out.append(cur);
            cur = Segment();
        }
    }
    if (!cur.runs.isEmpty())
        out.append(cur);
    return out;
}

struct State {
    struct List { bool ordered; quint64 next; QChar delimiter; QString marker; int task; bool pending; };
    struct Span { MD_SPANTYPE type; int link; };

    QString baseDir;
    Document doc;
    QVector<List> lists;
    QVector<Span> spans;
    QHash<QString, int> anchors;
    int quoteDepth = 0;
    int depth = 0, events = 0, tableCells = 0;
    bool active = false;
    bool inTable = false, tableTooBig = false;
    int imageDepth = 0;
    Block cur, image, table;
    QVector<Cell> row;
    Cell cell;
    bool inCell = false;

    bool fail(const char *why)
    {
        if (doc.fallbackReason.isEmpty())
            doc.fallbackReason = QString::fromLatin1(why);
        return true;
    }

    // Opens a leaf block. A list item's marker goes to the first block of the item.
    void begin(BlockType type)
    {
        active = true;
        cur = Block();
        cur.type = type;
        cur.quoteDepth = quoteDepth;
        cur.listDepth = lists.size();
        if (!lists.isEmpty() && lists.last().pending) {
            cur.marker = lists.last().marker;
            cur.task = lists.last().task;
            lists.last().pending = false;
        }
    }

    void push(Block &b)
    {
        doc.blocks.append(b);
    }

    void finish()
    {
        if (!active)
            return;
        active = false;
        if (inCell) {
            cell.text = cur.text;
            return;
        }
        if (cur.type == Heading) {
            QString base = slug(cur.text.plain);
            QString anchor = base;
            int n = anchors.value(base, 0);
            if (n > 0)
                anchor = base + QLatin1Char('-') + QString::number(n);
            anchors[base] = n + 1;
            cur.anchor = anchor;
            const QString title = cur.text.plain.simplified();
            TocEntry h = { cur.level, title, anchor, doc.blocks.size() };
            doc.headings.append(h);
            if (doc.title.isEmpty() && cur.level == 1)
                doc.title = title;
        }
        if (cur.type == Paragraph && cur.text.plain.size() > SplitChars) {
            const QVector<Segment> parts = splitSegment(cur.text, SplitChars);
            for (int i = 0; i < parts.size(); ++i) {
                Block b = cur;
                b.text = parts.at(i);
                if (i > 0) {
                    b.marker.clear();
                    b.task = -1;
                    b.continued = true;
                }
                push(b);
            }
            return;
        }
        if (cur.type == CodeBlock && (cur.text.plain.count(QLatin1Char('\n')) >= CodeChunkLines || cur.text.plain.size() > CodeChunkLines * 200)) {
            const QStringList lines = cur.text.plain.split(QLatin1Char('\n'));
            QStringList part;
            int chars = 0;
            bool first = true;
            for (int i = 0; i <= lines.size(); ++i) {
                if (i == lines.size() || part.size() >= CodeChunkLines || chars > CodeChunkLines * 200) {
                    Block b = cur;
                    b.text = Segment();
                    b.text.append(part.join(QLatin1Char('\n')), 0, -1);
                    b.continued = !first;
                    if (!first) {
                        b.marker.clear();
                        b.task = -1;
                    }
                    push(b);
                    first = false;
                    part.clear();
                    chars = 0;
                    if (i == lines.size())
                        break;
                }
                part.append(lines.at(i));
                chars += lines.at(i).size() + 1;
            }
            return;
        }
        push(cur);
    }

    bool countBlock()
    {
        return doc.blocks.size() >= MaxBlocks && fail("block-limit");
    }

    quint8 style() const
    {
        quint8 s = 0;
        for (const Span &span : spans) {
            switch (span.type) {
            case MD_SPAN_STRONG: s |= Bold; break;
            case MD_SPAN_EM: s |= Italic; break;
            case MD_SPAN_CODE: s |= Code; break;
            case MD_SPAN_DEL: s |= Strike; break;
            default: break;
            }
        }
        return s;
    }

    int link() const
    {
        for (int i = spans.size() - 1; i >= 0; --i)
            if (spans.at(i).link >= 0)
                return spans.at(i).link;
        return -1;
    }

    void addText(const QString &text)
    {
        if (imageDepth > 0 && !inCell) {
            image.imageAlt += text;
            return;
        }
        if (!active)
            begin(Paragraph);
        cur.text.append(text, cur.type == CodeBlock ? 0 : style(), cur.type == CodeBlock ? -1 : link());
    }

    static int enterBlock(MD_BLOCKTYPE t, void *detail, void *data)
    {
        State &s = *static_cast<State *>(data);
        if (++s.depth > MaxDepth && s.fail("nesting-limit"))
            return 1;
        if (s.countBlock())
            return 1;
        // Tight-list items have no paragraph callbacks: give an otherwise empty item its marker row before
        // its child list.
        if ((t == MD_BLOCK_UL || t == MD_BLOCK_OL) && !s.lists.isEmpty() && s.lists.last().pending && !s.inTable) {
            s.begin(Paragraph);
            s.finish();
        }
        if (s.active && !s.inTable && (t == MD_BLOCK_UL || t == MD_BLOCK_OL || t == MD_BLOCK_QUOTE
                                       || t == MD_BLOCK_CODE || t == MD_BLOCK_TABLE || t == MD_BLOCK_HR
                                       || t == MD_BLOCK_H || t == MD_BLOCK_P))
            s.finish();
        switch (t) {
        case MD_BLOCK_QUOTE:
            ++s.quoteDepth;
            break;
        case MD_BLOCK_UL:
            s.lists.append(List{ false, 0, QChar(), QString(), -1, false });
            break;
        case MD_BLOCK_OL: {
            const MD_BLOCK_OL_DETAIL *d = static_cast<MD_BLOCK_OL_DETAIL *>(detail);
            s.lists.append(List{ true, d->start, QChar::fromLatin1(d->mark_delimiter ? d->mark_delimiter : '.'), QString(), -1, false });
            break;
        }
        case MD_BLOCK_LI: {
            List &l = s.lists.last();
            const int level = s.lists.size() - 1;
            l.marker = l.ordered ? QString::number(l.next++) + l.delimiter
                                 : (level % 2 == 0 ? QString(QChar(0x2022)) : QString(QChar(0x2013)));
            const MD_BLOCK_LI_DETAIL *d = static_cast<MD_BLOCK_LI_DETAIL *>(detail);
            l.task = d && d->is_task ? (d->task_mark == ' ' ? 0 : 1) : -1;
            if (l.task >= 0 && !l.ordered)
                l.marker.clear(); // the check box replaces the bullet
            l.pending = true;
            break;
        }
        case MD_BLOCK_H:
            s.begin(Heading);
            s.cur.level = int(static_cast<MD_BLOCK_H_DETAIL *>(detail)->level);
            break;
        case MD_BLOCK_P:
            if (!s.inTable)
                s.begin(Paragraph);
            break;
        case MD_BLOCK_HR:
            s.begin(Rule);
            break;
        case MD_BLOCK_CODE:
            s.begin(CodeBlock);
            s.cur.language = attribute(static_cast<MD_BLOCK_CODE_DETAIL *>(detail)->lang).trimmed();
            break;
        case MD_BLOCK_TABLE:
            s.begin(Table);
            s.table = s.cur;
            s.table.columns = int(static_cast<MD_BLOCK_TABLE_DETAIL *>(detail)->col_count);
            s.active = false;
            s.inTable = true;
            s.tableTooBig = false;
            s.tableCells = 0;
            break;
        case MD_BLOCK_TR:
            s.row.clear();
            break;
        case MD_BLOCK_TH:
        case MD_BLOCK_TD: {
            if (++s.tableCells > MaxTableCells)
                s.tableTooBig = true;
            s.cell = Cell();
            s.cell.header = t == MD_BLOCK_TH;
            const MD_ALIGN align = static_cast<MD_BLOCK_TD_DETAIL *>(detail)->align;
            s.cell.align = align == MD_ALIGN_RIGHT ? AlignRight : align == MD_ALIGN_CENTER ? AlignCenter : AlignLeft;
            s.inCell = true;
            s.begin(Paragraph);
            break;
        }
        default:
            break;
        }
        return 0;
    }

    static int leaveBlock(MD_BLOCKTYPE t, void *, void *data)
    {
        State &s = *static_cast<State *>(data);
        switch (t) {
        case MD_BLOCK_LI:
            if (s.lists.last().pending) {
                s.begin(Paragraph); // empty item: keep its marker
                s.active = true;
            }
            s.finish();
            break;
        case MD_BLOCK_QUOTE:
            s.finish();
            --s.quoteDepth;
            break;
        case MD_BLOCK_UL:
        case MD_BLOCK_OL:
            s.finish();
            s.lists.removeLast();
            break;
        case MD_BLOCK_H:
        case MD_BLOCK_P:
        case MD_BLOCK_HR:
            if (!s.inTable)
                s.finish();
            break;
        case MD_BLOCK_CODE:
            // MD4C ends every code line with "\n"; the block does not need the last one.
            if (!s.cur.text.runs.isEmpty() && s.cur.text.plain.endsWith(QLatin1Char('\n'))) {
                s.cur.text.plain.chop(1);
                Run &last = s.cur.text.runs.last();
                last.text.chop(1);
                if (last.text.isEmpty())
                    s.cur.text.runs.removeLast();
            }
            s.finish();
            break;
        case MD_BLOCK_TH:
        case MD_BLOCK_TD:
            s.finish();
            s.inCell = false;
            s.row.append(s.cell);
            break;
        case MD_BLOCK_TR:
            s.table.rows.append(s.row);
            s.table.columns = qMax(s.table.columns, s.row.size());
            break;
        case MD_BLOCK_TABLE:
            s.inTable = false;
            if (s.tableTooBig) {
                // Too many cells for a light grid: show the table as text instead.
                Block text = s.table;
                text.type = CodeBlock;
                text.rows.clear();
                QStringList lines;
                for (const QVector<Cell> &r : s.table.rows) {
                    QStringList cells;
                    for (const Cell &c : r)
                        cells.append(c.text.plain);
                    lines.append(cells.join(QStringLiteral(" | ")));
                }
                text.text = Segment();
                text.text.append(lines.join(QLatin1Char('\n')), 0, -1);
                s.push(text);
            } else {
                s.push(s.table);
            }
            s.table = Block();
            break;
        default:
            break;
        }
        --s.depth;
        return 0;
    }

    static int enterSpan(MD_SPANTYPE t, void *detail, void *data)
    {
        State &s = *static_cast<State *>(data);
        if ((++s.depth > MaxDepth && s.fail("nesting-limit")) || (++s.events > MaxEvents && s.fail("size-limit")))
            return 1;
        int link = -1;
        if (t == MD_SPAN_A) {
            const MD_SPAN_A_DETAIL *d = static_cast<MD_SPAN_A_DETAIL *>(detail);
            QString href = attribute(d->href);
            if (d->is_autolink) {
                const bool scheme = href.contains(QStringLiteral("://")) || href.startsWith(QStringLiteral("mailto:"), Qt::CaseInsensitive);
                if (!scheme && href.startsWith(QStringLiteral("www."), Qt::CaseInsensitive))
                    href.prepend(QStringLiteral("http://"));
                else if (!scheme && href.contains(QLatin1Char('@')))
                    href.prepend(QStringLiteral("mailto:"));
            }
            link = s.doc.links.size();
            s.doc.links.append(href);
        } else if (t == MD_SPAN_IMG && !s.inCell) {
            if (s.imageDepth++ == 0) {
                if (s.countBlock())
                    return 1;
                // An image is its own block: text before it ends the paragraph, the item marker moves to it.
                Block img;
                img.quoteDepth = s.quoteDepth;
                img.listDepth = s.lists.size();
                if (s.active && s.cur.text.plain.trimmed().isEmpty() && s.cur.type == Paragraph) {
                    img.marker = s.cur.marker;
                    img.task = s.cur.task;
                    img.listDepth = s.cur.listDepth;
                    img.quoteDepth = s.cur.quoteDepth;
                    s.active = false;
                } else if (s.active) {
                    s.finish();
                } else if (!s.lists.isEmpty() && s.lists.last().pending) {
                    img.marker = s.lists.last().marker;
                    img.task = s.lists.last().task;
                    s.lists.last().pending = false;
                }
                img.imageLink = s.link();
                resolveImage(img, attribute(static_cast<MD_SPAN_IMG_DETAIL *>(detail)->src), s.baseDir);
                s.image = img;
            }
        }
        s.spans.append(Span{ t, link });
        return 0;
    }

    static int leaveSpan(MD_SPANTYPE t, void *, void *data)
    {
        State &s = *static_cast<State *>(data);
        s.spans.removeLast();
        --s.depth;
        if (t == MD_SPAN_IMG && !s.inCell && --s.imageDepth == 0) {
            s.image.imageAlt = s.image.imageAlt.simplified();
            s.push(s.image);
            s.image = Block();
        }
        return 0;
    }

    static int text(MD_TEXTTYPE t, const MD_CHAR *text, MD_SIZE size, void *data)
    {
        State &s = *static_cast<State *>(data);
        if (++s.events > MaxEvents && s.fail("size-limit"))
            return 1;
        QString v;
        switch (t) {
        case MD_TEXT_BR: v = QStringLiteral("\n"); break;
        case MD_TEXT_SOFTBR: v = QStringLiteral(" "); break;
        case MD_TEXT_ENTITY: v = decodeEntity(QByteArray(text, int(size))); break;
        case MD_TEXT_NULLCHAR: v = scalar(0); break;
        default: v = QString::fromUtf8(text, int(size)); break;
        }
        if (s.inCell && v == QLatin1String("\n"))
            v = QStringLiteral(" ");
        s.addText(v);
        return 0;
    }
};

} // namespace

Document parse(const QString &source, const QString &baseDir)
{
    State s;
    s.baseDir = baseDir;
    const QByteArray utf8 = source.toUtf8();
    MD_PARSER parser = {};
    parser.flags = MD_FLAG_NOHTML | MD_FLAG_TABLES | MD_FLAG_STRIKETHROUGH | MD_FLAG_TASKLISTS | MD_FLAG_PERMISSIVEAUTOLINKS;
    parser.enter_block = State::enterBlock;
    parser.leave_block = State::leaveBlock;
    parser.enter_span = State::enterSpan;
    parser.leave_span = State::leaveSpan;
    parser.text = State::text;
    const int rc = md_parse(utf8.constData(), MD_SIZE(utf8.size()), &parser, &s);
    // MD4C 0.5.2 can return 0 after a callback abort, so the reason latched by the callbacks decides.
    if (rc != 0 && s.doc.fallbackReason.isEmpty())
        s.doc.fallbackReason = QStringLiteral("parse-error");
    if (!s.doc.fallbackReason.isEmpty()) {
        Document failed;
        failed.fallbackReason = s.doc.fallbackReason;
        return failed;
    }
    if (s.doc.title.isEmpty() && !s.doc.headings.isEmpty())
        s.doc.title = s.doc.headings.first().title;
    return s.doc;
}

Document sourceView(const QString &source)
{
    Document doc;
    QString chunk;
    int lines = 0;
    auto flush = [&]() {
        if (chunk.isEmpty() && lines == 0)
            return;
        Block b;
        b.type = Source;
        b.text.append(chunk, 0, -1);
        doc.blocks.append(b);
        chunk.clear();
        lines = 0;
    };
    const QStringList all = source.split(QLatin1Char('\n'));
    for (int i = 0; i < all.size(); ++i) {
        QString line = all.at(i);
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        // A very long line is cut into pieces of its own.
        while (line.size() > SourceChunkChars) {
            flush();
            int cut = SourceChunkChars;
            if (line.at(cut - 1).isHighSurrogate())
                --cut;
            chunk = line.left(cut);
            lines = 1;
            flush();
            line = line.mid(cut);
        }
        if (lines >= SourceChunkLines || chunk.size() + line.size() > SourceChunkChars)
            flush();
        if (lines > 0)
            chunk += QLatin1Char('\n');
        chunk += line;
        ++lines;
    }
    flush();
    return doc;
}

QString slug(const QString &text)
{
    // GitHub's rule: lower case, drop punctuation, spaces become hyphens (letters of any script stay).
    QString out;
    const QString lower = text.trimmed().toLower();
    for (const QChar ch : lower) {
        if (ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('-') || ch.isMark())
            out += ch;
        else if (ch == QLatin1Char(' '))
            out += QLatin1Char('-');
    }
    return out;
}

static const char *const markdownSuffixes[] = { "md", "markdown", "mdown", "mkd", "mkdn", "mdwn", "mdtxt", "mdtext" };

bool isMarkdownFile(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix();
    for (const char *s : markdownSuffixes)
        if (suffix.compare(QLatin1String(s), Qt::CaseInsensitive) == 0)
            return true;
    return false;
}

QStringList markdownNameFilters()
{
    QStringList filters;
    for (const char *s : markdownSuffixes)
        filters.append(QStringLiteral("*.") + QLatin1String(s));
    return filters;
}

namespace {
QString escapeText(const QString &text, bool preformatted, bool &lineStart, bool &lastSpace)
{
    QString out;
    out.reserve(text.size() + 16);
    for (const QChar ch : text) {
        const ushort u = ch.unicode();
        if (u == '\n') {
            out += QStringLiteral("<br/>");
            lineStart = true;
            lastSpace = false;
            continue;
        }
        if (preformatted && u == '\t') {
            out += QStringLiteral("&nbsp;&nbsp;&nbsp;&nbsp;");
            lastSpace = true;
            lineStart = false;
            continue;
        }
        if (preformatted && u == ' ') {
            // Keep indentation and runs of spaces, but leave single spaces breakable.
            out += (lineStart || lastSpace) ? QStringLiteral("&nbsp;") : QStringLiteral(" ");
            lastSpace = true;
            lineStart = false;
            continue;
        }
        lastSpace = false;
        lineStart = false;
        switch (u) {
        case '<': out += QStringLiteral("&lt;"); break;
        case '>': out += QStringLiteral("&gt;"); break;
        case '&': out += QStringLiteral("&amp;"); break;
        case '"': out += QStringLiteral("&quot;"); break;
        case 0: out += QChar(0xfffd); break;
        default: out += ch; break;
        }
    }
    return out;
}
}

QString toHtml(const Segment &segment, const QVector<Range> &matches, int current, const Colors &colors, bool preformatted)
{
    QString out;
    out.reserve(segment.plain.size() * 5 / 4 + 32);
    int pos = 0, mi = 0;
    bool lineStart = true, lastSpace = false;
    for (const Run &r : segment.runs) {
        int i = 0;
        while (i < r.text.size()) {
            const int abs = pos + i;
            while (mi < matches.size() && matches.at(mi).second <= abs)
                ++mi;
            const bool inMatch = mi < matches.size() && matches.at(mi).first <= abs;
            int end = r.text.size();
            if (inMatch)
                end = qMin(end, matches.at(mi).second - pos);
            else if (mi < matches.size())
                end = qMin(end, matches.at(mi).first - pos);
            const QString piece = r.text.mid(i, end - i);
            QString open, close;
            if (r.link >= 0) {
                open += QStringLiteral("<a href=\"L%1\" style=\"color:%2\">").arg(r.link).arg(colors.link);
                close.prepend(QStringLiteral("</a>"));
            }
            if (inMatch) {
                open += QStringLiteral("<span style=\"background-color:%1;color:%2\">")
                        .arg(mi == current ? colors.currentMatch : colors.match, colors.matchText);
                close.prepend(QStringLiteral("</span>"));
            }
            if (r.style & Bold) { open += QStringLiteral("<b>"); close.prepend(QStringLiteral("</b>")); }
            if (r.style & Italic) { open += QStringLiteral("<i>"); close.prepend(QStringLiteral("</i>")); }
            if (r.style & Strike) { open += QStringLiteral("<s>"); close.prepend(QStringLiteral("</s>")); }
            if (r.style & Code) {
                open += inMatch ? QStringLiteral("<span style=\"font-family:monospace\">")
                                : QStringLiteral("<span style=\"font-family:monospace;color:%1\">").arg(colors.code);
                close.prepend(QStringLiteral("</span>"));
            }
            out += open;
            out += escapeText(piece, preformatted || (r.style & Code), lineStart, lastSpace);
            out += close;
            i = end;
        }
        pos += r.text.size();
    }
    return out;
}

} // namespace Markdown
