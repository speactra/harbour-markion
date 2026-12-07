#ifndef MARKION_MARKDOWN_H
#define MARKION_MARKDOWN_H

#include <QString>
#include <QStringList>
#include <QVector>
#include <QPair>

// Markdown parsing into a flat list of display blocks (MD4C), independent of QML.
// The block, list and quote walk comes from the author's Hermaion app (MIT); Markion adds heading anchors,
// a link table, images, task lists, strikethrough and autolinks.
namespace Markdown {

enum Style : quint8 { Bold = 1, Italic = 2, Code = 4, Strike = 8 };

// A run of text with one style. A hard line break is a run whose text is "\n".
struct Run {
    QString text;
    quint8 style = 0;
    int link = -1;   // index into Document::links, -1 = no link
};

// Searchable text unit: the plain text is exactly the concatenation of the run texts.
struct Segment {
    QVector<Run> runs;
    QString plain;
    void append(const QString &text, quint8 style, int link);
};

enum Align { AlignLeft, AlignCenter, AlignRight };

struct Cell {
    Segment text;
    bool header = false;
    int align = AlignLeft;
};

enum BlockType { Paragraph, Heading, CodeBlock, Rule, Table, Image, Source };
enum ImageState { ImageLocal, ImageMissing, ImageRemote, ImageUnsupported };

struct Block {
    BlockType type = Paragraph;
    int level = 0;          // heading level
    int quoteDepth = 0;
    int listDepth = 0;
    int task = -1;          // -1 = not a task item, 0 = open, 1 = done
    QString marker;         // list marker shown left of the block ("1.", "•")
    QString anchor;         // heading anchor (GitHub style slug)
    QString language;       // code block info string
    Segment text;           // paragraph, heading, code and source text
    QVector<QVector<Cell> > rows;
    int columns = 0;
    QString imageUrl;       // file:// URL of a readable local image
    QString imageAlt;
    QString imageTarget;    // resolved path or remote URL (for messages)
    int imageState = ImageLocal;
    int imageLink = -1;     // link the image is wrapped in
    bool continued = false; // continues the previous block (a long code block or paragraph split in parts)
};

struct TocEntry {
    int level;
    QString title;
    QString anchor;
    int block;
};

struct Document {
    QVector<Block> blocks;
    QVector<TocEntry> headings;
    QStringList links;      // raw link destinations (validated only when activated)
    QString title;          // first level 1 heading (or first heading)
    QString fallbackReason; // non-empty: the parser gave up (limits); show the source instead
};

enum Limits {
    MaxDepth = 64,          // block/span nesting
    MaxBlocks = 200000,
    MaxTableCells = 2000,   // a larger table is shown as text
    MaxEvents = 8000000,
    SplitChars = 4000,      // longer paragraphs are split into several blocks (list rows stay light)
    CodeChunkLines = 200,   // likewise long code blocks
    SourceChunkLines = 40,
    SourceChunkChars = 4000
};

// baseDir resolves relative image paths. Never touches the network.
Document parse(const QString &source, const QString &baseDir);
// The unformatted Markdown split into light blocks for the source view.
Document sourceView(const QString &source);

QString slug(const QString &text);
bool isMarkdownFile(const QString &path);
QStringList markdownNameFilters();

struct Colors {
    QString link, code, match, currentMatch, matchText;
};
typedef QPair<int, int> Range; // [start, end) in Segment::plain

// Rich text for a QML Text item (Text.RichText). preformatted keeps spaces and line breaks (code, source).
QString toHtml(const Segment &segment, const QVector<Range> &matches, int current,
               const Colors &colors, bool preformatted);

} // namespace Markdown

#endif
