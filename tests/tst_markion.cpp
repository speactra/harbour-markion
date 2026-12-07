// Behavioural tests for Markion's C++ core: parsing, rendering to rich text, search, link and path
// validation, file loading and history. Run with tests/run.sh (SDK build shell, real aarch64 binary).
#include "document.h"
#include "history.h"
#include "markdown.h"
#include "paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <cstdio>

using namespace Markdown;

static int failures = 0, checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { ++checks; const auto va = (a); const auto vb = (b); if (!(va == vb)) { ++failures; \
    std::fprintf(stderr, "FAIL %s:%d: %s == %s\n  got:      %s\n  expected: %s\n", __FILE__, __LINE__, #a, #b, \
    qPrintable(QVariant(va).toString()), qPrintable(QVariant(vb).toString())); } } while (0)

static QString u(const char *s) { return QString::fromUtf8(s); }

static void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    f.open(QIODevice::WriteOnly);
    f.write(data);
}

static void waitFor(MarkdownDocument &d)
{
    if (d.status() != MarkdownDocument::Loading)
        return;
    QEventLoop loop;
    QObject::connect(&d, &MarkdownDocument::statusChanged, &loop, [&] {
        if (d.status() != MarkdownDocument::Loading)
            loop.quit();
    });
    QTimer::singleShot(30000, &loop, &QEventLoop::quit);
    loop.exec();
}

static QString html(const BlockModel *m, int row) { return m->data(m->index(row), BlockModel::HtmlRole).toString(); }
static QString type(const BlockModel *m, int row) { return m->data(m->index(row), BlockModel::TypeRole).toString(); }

static void testHeadingsAndAnchors()
{
    const Document d = parse(u("# Översikt & mål\n\n## Install\n\n## Install\n\n### A_b-c 1.2\n\n#### Four\n\n##### Five\n\n###### Six\n"), QString());
    CHECK_EQ(d.headings.size(), 7);
    CHECK_EQ(d.title, u("Översikt & mål"));
    CHECK_EQ(d.headings.at(0).anchor, u("översikt--mål"));
    CHECK_EQ(d.headings.at(1).anchor, u("install"));
    CHECK_EQ(d.headings.at(2).anchor, u("install-1"));
    CHECK_EQ(d.headings.at(3).anchor, u("a_b-c-12"));
    QStringList levels;
    for (const TocEntry &h : d.headings)
        levels << QString::number(h.level);
    CHECK_EQ(levels.join(","), u("1,2,2,3,4,5,6"));
}

static void testInlineStyles()
{
    const Document d = parse(u("**bold** *it* ~~gone~~ `co<de>` [x](https://example.org)"), QString());
    CHECK_EQ(d.blocks.size(), 1);
    const Segment &s = d.blocks.first().text;
    CHECK_EQ(s.plain, u("bold it gone co<de> x"));
    Colors c; c.link = "#111111"; c.code = "#222222"; c.match = "#333333"; c.currentMatch = "#444444"; c.matchText = "#555555";
    const QString h = toHtml(s, QVector<Range>(), -1, c, false);
    CHECK(h.contains("<b>bold</b>"));
    CHECK(h.contains("<i>it</i>"));
    CHECK(h.contains("<s>gone</s>"));
    CHECK(h.contains("font-family:monospace"));
    CHECK(h.contains("co&lt;de&gt;"));
    CHECK(h.contains("<a href=\"L0\" style=\"color:#111111\">x</a>"));
    CHECK_EQ(d.links.size(), 1);
    CHECK_EQ(d.links.first(), u("https://example.org"));
}

static void testRawHtmlIsText()
{
    const Document d = parse(u("<script>alert(1)</script>\n\nA <img src=x onerror=alert(1)> b\n\n<a href=\"javascript:x\">y</a>"), QString());
    Colors c;
    QString all;
    for (const Block &b : d.blocks)
        all += toHtml(b.text, QVector<Range>(), -1, c, false);
    CHECK(!all.contains("<script"));
    CHECK(!all.contains("<img"));
    CHECK(all.contains("&lt;script&gt;"));
    CHECK(all.contains("&lt;img src=x onerror=alert(1)&gt;"));
    CHECK(d.links.isEmpty()); // raw HTML anchors are never links
}

static void testLists()
{
    const Document d = parse(u("- one\n- two\n  - nested\n    1. deep\n- three\n\n3) a\n4) b\n\n- [ ] todo\n- [x] done\n"), QString());
    QStringList markers; QList<int> depths; QList<int> tasks;
    for (const Block &b : d.blocks) { markers << b.marker; depths << b.listDepth; tasks << b.task; }
    CHECK_EQ(d.blocks.size(), 9);
    CHECK_EQ(markers.at(0), QString(QChar(0x2022)));
    CHECK_EQ(depths.at(2), 2);
    CHECK_EQ(markers.at(2), QString(QChar(0x2013)));
    CHECK_EQ(markers.at(3), u("1."));
    CHECK_EQ(depths.at(3), 3);
    CHECK_EQ(markers.at(5), u("3)"));
    CHECK_EQ(markers.at(6), u("4)"));
    CHECK_EQ(tasks.at(7), 0);
    CHECK_EQ(tasks.at(8), 1);
    CHECK_EQ(d.blocks.at(8).text.plain, u("done"));
}

static void testQuotesRulesCode()
{
    const Document d = parse(u("> quote\n> > inner\n\n---\n\n```python\nprint('hi')\n  indented\n```\n\n    old style\n"), QString());
    CHECK_EQ(d.blocks.at(0).quoteDepth, 1);
    CHECK_EQ(d.blocks.at(1).quoteDepth, 2);
    CHECK_EQ(int(d.blocks.at(2).type), int(Rule));
    CHECK_EQ(int(d.blocks.at(3).type), int(CodeBlock));
    CHECK_EQ(d.blocks.at(3).language, u("python"));
    CHECK_EQ(d.blocks.at(3).text.plain, u("print('hi')\n  indented"));
    CHECK_EQ(d.blocks.at(4).text.plain, u("old style"));
    Colors c;
    const QString h = toHtml(d.blocks.at(3).text, QVector<Range>(), -1, c, true);
    CHECK(h.contains("<br/>&nbsp;&nbsp;indented"));
}

static void testTables()
{
    const Document d = parse(u("| Namn | Ålder | Ort |\n|:--|--:|:-:|\n| Åsa | 42 | Umeå |\n| Bo | 7 | [Kiruna](#x) |\n"), QString());
    CHECK_EQ(d.blocks.size(), 1);
    const Block &t = d.blocks.first();
    CHECK_EQ(int(t.type), int(Table));
    CHECK_EQ(t.columns, 3);
    CHECK_EQ(t.rows.size(), 3);
    CHECK(t.rows.at(0).at(0).header);
    CHECK_EQ(t.rows.at(1).at(1).align, int(AlignRight));
    CHECK_EQ(t.rows.at(1).at(2).align, int(AlignCenter));
    CHECK_EQ(t.rows.at(1).at(0).text.plain, u("Åsa"));
    CHECK_EQ(t.rows.at(2).at(2).text.runs.first().link, 0);

    QString big = "| a | b |\n|---|---|\n";
    for (int i = 0; i < 2100; ++i)
        big += QString("| %1 | x |\n").arg(i);
    const Document b = parse(big, QString());
    CHECK_EQ(b.blocks.size(), 1);
    CHECK_EQ(int(b.blocks.first().type), int(CodeBlock)); // too many cells for a grid: shown as text
    CHECK(b.blocks.first().text.plain.contains("2099 | x"));
}

static void testAutolinks()
{
    const Document d = parse(u("See www.example.com, https://a.example/x?y=1 and mail@example.com."), QString());
    CHECK_EQ(d.links.size(), 3);
    CHECK_EQ(d.links.value(0), u("http://www.example.com"));
    CHECK_EQ(d.links.value(1), u("https://a.example/x?y=1"));
    CHECK_EQ(d.links.value(2), u("mailto:mail@example.com"));
}

static void testImages(const QString &dir)
{
    writeFile(dir + "/img/bild ett.png", QByteArray("\x89PNG\r\n\x1a\n", 8));
    const QString md = u("Före ![Alt *text*](img/bild%20ett.png \"t\") efter\n\n![saknas](nope.png)\n\n![fjärr](https://example.org/a.png)\n\n![data](data:image/png;base64,AAAA)\n\n[![länkad](img/bild%20ett.png)](https://example.org)\n\n- ![i lista](img/bild ett.png)\n");
    const Document d = parse(md, dir);
    QStringList types;
    for (const Block &b : d.blocks) types << QString::number(b.type);
    CHECK_EQ(d.blocks.size(), 8);
    CHECK_EQ(d.blocks.at(0).text.plain, u("Före "));
    CHECK_EQ(int(d.blocks.at(1).type), int(Image));
    CHECK_EQ(d.blocks.at(1).imageState, int(ImageLocal));
    CHECK_EQ(d.blocks.at(1).imageAlt, u("Alt text"));
    CHECK(d.blocks.at(1).imageUrl.startsWith("file:///"));
    CHECK(d.blocks.at(1).imageUrl.endsWith("img/bild%20ett.png"));
    CHECK_EQ(d.blocks.at(2).text.plain, u(" efter"));
    CHECK_EQ(d.blocks.at(3).imageState, int(ImageMissing));
    CHECK_EQ(d.blocks.at(4).imageState, int(ImageRemote));
    CHECK(d.blocks.at(4).imageUrl.isEmpty()); // never loaded
    CHECK_EQ(d.blocks.at(5).imageState, int(ImageUnsupported));
    CHECK_EQ(d.blocks.at(6).imageLink, 0);
    CHECK_EQ(d.blocks.at(7).marker, QString(QChar(0x2022)));
    CHECK_EQ(d.blocks.at(7).imageState, int(ImageLocal));
}

static void testLongContent()
{
    QString words;
    for (int i = 0; i < 3000; ++i) words += u("ord ");
    const Document d = parse(words, QString());
    CHECK(d.blocks.size() >= 3);
    CHECK(!d.blocks.at(0).continued);
    CHECK(d.blocks.at(1).continued);
    int total = 0;
    for (const Block &b : d.blocks) { total += b.text.plain.size(); CHECK(b.text.plain.size() <= SplitChars); }
    CHECK_EQ(total, words.trimmed().size());

    const QString longLine(100000, QLatin1Char('x'));
    const Document l = parse(longLine, QString());
    CHECK(l.blocks.size() >= 25);

    QString code = "```\n";
    for (int i = 0; i < 450; ++i) code += QString("line %1\n").arg(i);
    code += "```\n";
    const Document c = parse(code, QString());
    CHECK_EQ(c.blocks.size(), 3);
    CHECK(c.blocks.at(2).continued);
    BlockModel model;
    model.setBlocks(c.blocks);
    const QString copied = model.copyText(1);
    CHECK(copied.startsWith("line 0\n"));
    CHECK(copied.endsWith("line 449"));
    CHECK_EQ(copied.count('\n'), 449);
    // A range that starts inside a split block takes the whole block.
    CHECK_EQ(model.copyRange(2, 2), copied);
}

static void testCopyRange()
{
    const Document d = parse(u("# Rubrik\n\nFörsta stycket.\n\n- ett\n- två\n  - djupare\n\n> citat\n\n- [x] klar\n\n---\n\n| a | b |\n|---|---|\n| 1 | 2 |\n"), QString());
    BlockModel model;
    model.setBlocks(d.blocks);
    const QString all = model.copyRange(0, d.blocks.size() - 1);
    CHECK_EQ(all, u("Rubrik\n\nFörsta stycket.\n\n• ett\n• två\n  – djupare\n\n> citat\n\n[x] klar\n\na\tb\n1\t2"));
    CHECK_EQ(model.copyRange(2, 1), u("Första stycket.\n\n• ett"));  // reversed range
    CHECK_EQ(model.copyRange(-5, 0), u("Rubrik"));
    CHECK_EQ(model.copyRange(0, 9999), all);
    BlockModel empty;
    CHECK_EQ(empty.copyRange(0, 3), QString());

    QString s;
    for (int i = 0; i < 100; ++i) s += QString("rad %1\n").arg(i);
    const Document src = sourceView(s);
    BlockModel source;
    source.setBlocks(src.blocks);
    CHECK(src.blocks.size() >= 3);
    const QString lines = source.copyRange(0, src.blocks.size() - 1);
    CHECK(lines.startsWith("rad 0\nrad 1\n"));
    CHECK(lines.contains("rad 39\nrad 40\n"));  // chunks join line by line
}

static void testSourceView()
{
    QString s;
    for (int i = 0; i < 100; ++i) s += QString("# rad %1\n").arg(i);
    s += QString(9000, QLatin1Char('y'));
    const Document d = sourceView(s);
    QString joined;
    for (int i = 0; i < d.blocks.size(); ++i) {
        CHECK_EQ(int(d.blocks.at(i).type), int(Source));
        CHECK(d.blocks.at(i).text.plain.size() <= SourceChunkChars);
    }
    CHECK(d.blocks.size() >= 5);
    CHECK_EQ(d.blocks.first().text.plain.left(7), u("# rad 0"));
}

static void testMalformed()
{
    // Unclosed constructs and absurd nesting must neither crash nor hang.
    const Document a = parse(u("```\nnever closed\n\n**bold\n\n[link](\n\n| a |\n|-\n"), QString());
    CHECK(a.fallbackReason.isEmpty());
    const Document b = parse(QString(500, QLatin1Char('>')) + " deep", QString());
    CHECK(!b.fallbackReason.isEmpty()); // too deep: shown as source instead
    const Document c = parse(QString(), QString());
    CHECK(c.blocks.isEmpty());
    const Document e = parse(QString::fromLatin1("a\0b", 3), QString());
    CHECK_EQ(e.blocks.size(), 1);
}

static void testSearch()
{
    const Document d = parse(u("# Åsa\n\nåsa ÅSA asa\n\n| åsa | x |\n|--|--|\n| y | Åsa |\n"), QString());
    BlockModel m;
    Colors c; c.match = "#aaaaaa"; c.currentMatch = "#bbbbbb"; c.matchText = "#cccccc";
    m.setColors(c);
    m.setBlocks(d.blocks);
    CHECK_EQ(m.search(u("åsa")), 5);
    CHECK_EQ(m.matches().at(0).block, 0);
    CHECK_EQ(m.matches().at(3).cell, 0);
    CHECK_EQ(m.matches().at(4).cell, 3);
    CHECK(html(&m, 1).contains("background-color:#aaaaaa"));
    m.setCurrent(2); // matches: heading, "åsa", "ÅSA", two cells
    const QString h = html(&m, 1);
    CHECK(h.contains("background-color:#bbbbbb;color:#cccccc\">ÅSA</span>"));
    const QVariantList rows = m.data(m.index(2), BlockModel::RowsRole).toList();
    CHECK(rows.at(0).toList().at(0).toMap().value("html").toString().contains("background-color"));
    CHECK_EQ(m.search(QString()), 0);
    CHECK(!html(&m, 1).contains("background-color"));
}

static void testLocalPath()
{
    CHECK_EQ(Paths::localPath(u("file:///home/defaultuser/Documents/Mina%20filer/%C3%A5%C3%A4%C3%B6.md")),
             u("/home/defaultuser/Documents/Mina filer/åäö.md"));
    CHECK_EQ(Paths::localPath(u("/home/defaultuser/Documents/a b/../c.md")), u("/home/defaultuser/Documents/c.md"));
    CHECK_EQ(Paths::localPath(u("file://localhost/tmp/x.md")), u("/tmp/x.md"));
    CHECK(Paths::localPath(u("file://evil.example/tmp/x.md")).isEmpty());
    CHECK(Paths::localPath(u("https://example.org/x.md")).isEmpty());
    CHECK(Paths::localPath(u("javascript:alert(1)")).isEmpty());
    CHECK(Paths::localPath(u("/tmp/a\nb.md")).isEmpty());
    CHECK(Paths::localPath(QString()).isEmpty());
    CHECK(QDir::isAbsolutePath(Paths::localPath(u("relative.md"))));
}

static void testLinks(const QString &dir)
{
    writeFile(dir + "/docs/Guide ett.md", "# Guide\n");
    writeFile(dir + "/docs/sub/README.md", "# Sub\n");
    writeFile(dir + "/docs/data.pdf", "%PDF");
    const QString folder = dir + "/docs";
    QVariantMap r = Paths::resolveLink(u("#Översikt"), folder);
    CHECK_EQ(r.value("kind").toString(), u("anchor"));
    CHECK_EQ(r.value("fragment").toString(), u("Översikt"));
    r = Paths::resolveLink(u("Guide%20ett.md#install-steg"), folder);
    CHECK_EQ(r.value("kind").toString(), u("document"));
    CHECK_EQ(r.value("path").toString(), folder + "/Guide ett.md");
    CHECK_EQ(r.value("fragment").toString(), u("install-steg"));
    r = Paths::resolveLink(u("<Guide ett.md>"), folder); // MD4C strips <>; raw spaces are fine too
    r = Paths::resolveLink(u("Guide ett.md"), folder);
    CHECK_EQ(r.value("kind").toString(), u("document"));
    r = Paths::resolveLink(u("sub/"), folder);
    CHECK_EQ(r.value("kind").toString(), u("document"));
    CHECK_EQ(r.value("path").toString(), folder + "/sub/README.md");
    r = Paths::resolveLink(u("../docs/missing.md"), folder);
    CHECK_EQ(r.value("kind").toString(), u("missing"));
    r = Paths::resolveLink(u("data.pdf"), folder);
    CHECK_EQ(r.value("kind").toString(), u("file"));
    r = Paths::resolveLink(u("https://user@bank.example/login"), folder);
    CHECK_EQ(r.value("kind").toString(), u("external"));
    CHECK_EQ(r.value("host").toString(), u("bank.example"));
    CHECK(r.value("display").toString().contains("user@"));
    r = Paths::resolveLink(u("HTTP://example.org"), folder);
    CHECK_EQ(r.value("kind").toString(), u("external"));
    r = Paths::resolveLink(u("mailto:a@example.org"), folder);
    CHECK_EQ(r.value("kind").toString(), u("external"));
    for (const char *bad : { "javascript:alert(1)", "data:text/html,x", "tel:123", "intent://x", "vbscript:x" }) {
        r = Paths::resolveLink(u(bad), folder);
        CHECK_EQ(r.value("kind").toString(), u("unsupported"));
    }
    r = Paths::resolveLink(u("http://"), folder);
    CHECK_EQ(r.value("kind").toString(), u("invalid"));
    r = Paths::resolveLink(u("file:///etc/passwd"), folder);
    CHECK_EQ(r.value("kind").toString(), u("file")); // exists, but is not Markdown: never opened or handed on
}

static void testDocumentLoading(const QString &dir)
{
    const QString name = dir + u("/Mina dokument/Läs mig – åäö.md");
    writeFile(name, QByteArray("\xEF\xBB\xBF# Rubrik\r\n\r\nText med [länk](annan.md#del) och [ankare](#rubrik).\r\n"));
    writeFile(dir + u("/Mina dokument/annan.md"), "# Annan\n\n## Del\n");
    MarkdownDocument doc;
    doc.load(QUrl::fromLocalFile(name).toString());
    CHECK_EQ(doc.status(), int(MarkdownDocument::Loading));
    waitFor(doc);
    CHECK_EQ(doc.status(), int(MarkdownDocument::Ready));
    CHECK_EQ(doc.path(), name);
    CHECK_EQ(doc.fileName(), u("Läs mig – åäö.md"));
    CHECK_EQ(doc.title(), u("Rubrik"));
    CHECK(!doc.sourceText().contains('\r'));
    CHECK(!doc.sourceText().startsWith(QChar(0xfeff)));
    const BlockModel *blocks = static_cast<BlockModel *>(doc.blocks());
    CHECK_EQ(blocks->count(), 2);
    CHECK_EQ(type(blocks, 0), u("heading"));
    const QVariantMap link = doc.resolveLink("L0");
    CHECK_EQ(link.value("kind").toString(), u("document"));
    CHECK_EQ(link.value("path").toString(), dir + u("/Mina dokument/annan.md"));
    const QVariantMap anchor = doc.resolveLink("L1");
    CHECK_EQ(anchor.value("kind").toString(), u("anchor"));
    CHECK_EQ(anchor.value("block").toInt(), 0);
    CHECK_EQ(doc.resolveLink("L99").value("kind").toString(), u("invalid"));
    CHECK_EQ(doc.resolveLink("https://x").value("kind").toString(), u("invalid"));
    CHECK_EQ(doc.blockForAnchor("Rubrik"), 0);
    CHECK_EQ(doc.blockForAnchor("nope"), -1);
    CHECK_EQ(doc.headings().size(), 1);

    doc.setSearchText(u("TEXT"));
    CHECK_EQ(doc.matchCount(), 1);
    CHECK_EQ(doc.nextMatch(), 1);
    doc.setSourceMode(true);
    CHECK_EQ(doc.matchCount(), 1); // search follows the view
    doc.setSourceMode(false);

    MarkdownDocument missing;
    missing.load(dir + "/finns-inte.md");
    waitFor(missing);
    CHECK_EQ(missing.status(), int(MarkdownDocument::Error));
    CHECK(missing.errorString().contains("does not exist"));

    MarkdownDocument folder;
    folder.load(dir);
    waitFor(folder);
    CHECK_EQ(folder.status(), int(MarkdownDocument::Error));

    writeFile(dir + "/binary.md", QByteArray("abc\0def", 7));
    MarkdownDocument binary;
    binary.load(dir + "/binary.md");
    waitFor(binary);
    CHECK_EQ(binary.status(), int(MarkdownDocument::Error));
    CHECK(binary.errorString().contains("not a text file"));

    writeFile(dir + "/latin.md", QByteArray("# R\xE4ksm\xF6rg\xE5s\n"));
    MarkdownDocument latin;
    latin.load(dir + "/latin.md");
    waitFor(latin);
    CHECK_EQ(latin.title(), u("Räksmörgås"));
    CHECK(!latin.notice().isEmpty());

    writeFile(dir + "/empty.md", QByteArray());
    MarkdownDocument empty;
    empty.load(dir + "/empty.md");
    waitFor(empty);
    CHECK_EQ(empty.status(), int(MarkdownDocument::Ready));
    CHECK(empty.empty());

    MarkdownDocument remote;
    remote.load("https://example.org/a.md");
    CHECK_EQ(remote.status(), int(MarkdownDocument::Error));

    // Reloading while a load runs must not deliver the stale result.
    MarkdownDocument twice;
    twice.load(name);
    twice.load(dir + "/latin.md");
    waitFor(twice);
    CHECK_EQ(twice.title(), u("Räksmörgås"));
}

static void testHistory(const QString &dir)
{
    const QString file = dir + "/history/history.json";
    writeFile(dir + "/h/a.md", "a");
    writeFile(dir + "/h/b.md", "b");
    {
        History h(file);
        CHECK_EQ(h.count(), 0);
        h.touch(dir + "/h/a.md", "A");
        h.touch(dir + "/h/b.md", "B");
        h.touch(dir + "/h/a.md", u("A ny"));
        CHECK_EQ(h.count(), 2);
        CHECK_EQ(h.data(h.index(0), History::PathRole).toString(), dir + "/h/a.md");
        CHECK_EQ(h.data(h.index(0), History::TitleRole).toString(), u("A ny"));
        h.setPosition(dir + "/h/a.md", 12, 0.5, true);
        for (int i = 0; i < 60; ++i)
            h.touch(dir + QString("/h/x%1.md").arg(i), QString());
        CHECK_EQ(h.count(), int(History::MaxEntries));
    }
    {
        History h(file);
        CHECK_EQ(h.count(), int(History::MaxEntries));
        CHECK(h.position(dir + "/h/a.md").isEmpty()); // pushed out by newer entries
        h.clear();
        h.touch(dir + "/h/a.md", "A");
        h.setPosition(dir + "/h/a.md", 7, 0.25, false);
        h.touch(dir + "/h/b.md", "B");
    }
    {
        History h(file);
        const QVariantMap p = h.position(dir + "/h/a.md");
        CHECK_EQ(p.value("block").toInt(), 7);
        CHECK(qAbs(p.value("offset").toDouble() - 0.25) < 1e-9);
        CHECK_EQ(p.value("sourceMode").toBool(), false);
        CHECK(h.data(h.index(1), History::ExistsRole).toBool());
        QFile::remove(dir + "/h/a.md");
        h.refresh();
        CHECK(!h.data(h.index(1), History::ExistsRole).toBool());
        h.remove(1);
        CHECK_EQ(h.count(), 1);
        CHECK(h.position(dir + "/h/a.md").isEmpty());
    }
    writeFile(file, "not json {");
    History broken(file);
    CHECK_EQ(broken.count(), 0);
}

static void testPerformance(const QString &dir)
{
    // A large realistic document: timing is reported, the limits only catch pathological regressions.
    QString big;
    QTextStream out(&big);
    for (int i = 0; i < 4000; ++i) {
        out << "## Avsnitt " << i << u("\n\nLite **text** med *stil*, `kod` och en [länk](annan.md#a") << i << u("). Åäö.\n\n");
        if (i % 10 == 0)
            out << "| a | b | c |\n|---|---|---|\n| 1 | 2 | 3 |\n| 4 | 5 | 6 |\n\n```cpp\nint x = " << i << ";\n```\n\n- punkt\n  - under\n\n";
    }
    out.flush();
    writeFile(dir + "/big.md", big.toUtf8());
    QElapsedTimer t; t.start();
    MarkdownDocument doc;
    doc.load(dir + "/big.md");
    waitFor(doc);
    const qint64 ms = t.elapsed();
    const BlockModel *m = static_cast<BlockModel *>(doc.blocks());
    std::printf("perf: %d KiB -> %d blocks, %d headings, load+parse %lld ms\n", int(big.toUtf8().size() / 1024), m->count(),
                doc.headings().size(), ms);
    CHECK_EQ(doc.status(), int(MarkdownDocument::Ready));
    CHECK(m->count() > 8000);
    t.restart();
    doc.setSearchText(u("åäö"));
    std::printf("perf: search %d matches %lld ms\n", doc.matchCount(), t.elapsed());
    CHECK_EQ(doc.matchCount(), 4000);
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir tmp;
    const QString dir = tmp.path() + u("/test åäö");
    QDir().mkpath(dir);
    testHeadingsAndAnchors();
    testInlineStyles();
    testRawHtmlIsText();
    testLists();
    testQuotesRulesCode();
    testTables();
    testAutolinks();
    testImages(dir);
    testLongContent();
    testCopyRange();
    testSourceView();
    testMalformed();
    testSearch();
    testLocalPath();
    testLinks(dir);
    testDocumentLoading(dir);
    testHistory(dir);
    testPerformance(dir);
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
