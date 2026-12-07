import QtQuick 2.6
import Sailfish.Silica 1.0

// Walks the real app through its user flows. Each step: run() once, then until() is polled every 100 ms,
// then check() asserts. Context: app (the ApplicationWindow), markion, history, docsDir, qmlDir.
Item {
    id: driver

    property bool success: false
    property string stepName: "init"
    property int step: -1
    property int ticks: 0
    property var previousPage: null
    property int savedTop: -1
    readonly property string guidePath: docsDir + "/Läs mig – guide.md"
    readonly property string twoPath: docsDir + "/Del två.md"
    readonly property var stack: app.pageStack

    function uri(path) { return "file://" + encodeURI(path) }
    function current() { return stack.currentPage }
    function settled() { return !stack.busy }
    function docPage() { var p = current(); return p && p.objectName === "documentPage" ? p : null }
    function docReady() { var p = docPage(); return p !== null && p.document.status === 2 && p.restored && settled() }
    function find(item, name) {
        if (!item) return null
        if (item.objectName === name) return item
        var kids = item.children || []
        for (var i = 0; i < kids.length; i++) {
            var r = find(kids[i], name)
            if (r) return r
        }
        return null
    }
    function check(ok, message) { if (!ok) throw new Error(message) }
    function headingBlock(page, title) {
        var h = page.document.headings
        for (var i = 0; i < h.length; i++)
            if (h[i].title === title)
                return h[i].block
        return -1
    }
    function renderAll(list) {
        var kinds = {}
        for (var i = 0; i < list.count; i++) {
            list.positionViewAtIndex(i, ListView.Beginning)
            var item = list.itemAt(1, list.contentY + 1)
            if (item && item.kind !== undefined) {
                kinds[item.kind] = true
                check(item.height > 0, "block " + i + " (" + item.kind + ") has a height")
            }
        }
        list.positionViewAtBeginning()
        return kinds
    }

    property var steps: [
        { name: "a file given at start opens above the start page",
          until: docReady,
          check: function() {
              check(stack.depth === 2, "depth " + stack.depth)
              check(stack.previousPage(current()).objectName === "startPage", "start page below")
              check(docPage().document.path === twoPath, "path " + docPage().document.path)
          } },
        { name: "open a document from another app (file URI, spaces, åäö)",
          run: function() { markion.openQuiet([uri(guidePath)]) },
          until: docReady,
          check: function() {
              var p = docPage()
              check(stack.depth === 2, "start page + document, depth " + stack.depth)
              check(p.document.path === guidePath, "path " + p.document.path)
              check(p.document.title === "Markion-testdokument", "title " + p.document.title)
              check(p.listView.count > 20, "blocks " + p.listView.count)
              check(app.coverTitle === "Markion-testdokument", "cover title " + app.coverTitle)
              check(history.count === 2, "history " + history.count)
          } },
        { name: "every block renders (all delegate kinds)",
          check: function() {
              var kinds = renderAll(docPage().listView)
              var want = ["heading", "paragraph", "code", "table", "image", "rule"]
              for (var i = 0; i < want.length; i++)
                  check(kinds[want[i]] === true, "kind rendered: " + want[i] + " in " + JSON.stringify(kinds))
          } },
        { name: "raw HTML is shown as text",
          run: function() { docPage().document.searchText = "<script>" },
          check: function() {
              check(docPage().document.matchCount === 1, "script text found " + docPage().document.matchCount)
              docPage().document.searchText = ""
          } },
        { name: "search highlights and navigates",
          run: function() { var p = docPage(); p.openSearch(); p.searchInput.text = "åsa" },
          until: function() { var d = docPage().document; return d.matchCount >= 4 && d.currentMatch >= 0 },
          check: function() {
              var p = docPage(), d = p.document
              var first = d.currentMatch
              p.nextMatch()
              check(d.currentMatch === (first + 1) % d.matchCount, "next match " + d.currentMatch)
              p.previousMatch()
              check(d.currentMatch === first, "previous match " + d.currentMatch)
              p.closeSearch()
              check(d.matchCount === 0 && !p.searching, "search closed")
          } },
        { name: "contents page opens",
          run: function() { previousPage = docPage(); docPage().openContents() },
          until: function() { return current().objectName === "contentsPage" && settled() },
          check: function() { check(current().headings.length >= 8, "headings " + current().headings.length) } },
        { name: "contents entry goes to its heading",
          run: function() { current().selected(headingBlock(previousPage, "Listor")); stack.pop() },
          until: function() { return docPage() !== null && settled() },
          check: function() { check(docPage().topBlock === headingBlock(docPage(), "Listor"), "top block " + docPage().topBlock) } },
        { name: "anchor link jumps within the document",
          run: function() { docPage().goToBlock(0, 0); docPage().activateLink("L0") },
          check: function() { check(docPage().topBlock === headingBlock(docPage(), "Tabeller"), "top " + docPage().topBlock) } },
        { name: "relative link opens another document at its section",
          run: function() { docPage().activateLink("L1") },
          until: function() { return stack.depth === 3 && docReady() },
          check: function() {
              check(docPage().document.path === twoPath, "linked path " + docPage().document.path)
              check(docPage().topBlock === headingBlock(docPage(), "Avsnitt B"), "section top " + docPage().topBlock)
          } },
        { name: "back returns to the linking document",
          run: function() { stack.pop() },
          until: function() { return stack.depth === 2 && settled() },
          check: function() { check(docPage().document.path === guidePath, "back path") } },
        { name: "external link asks first",
          run: function() { docPage().activateLink("L2") },
          until: function() { return current().objectName === "linkDialog" && settled() },
          check: function() { check(current().canAccept && current().link.host === "example.org", "external dialog") } },
        { name: "dialog closes without opening", run: function() { stack.pop() }, until: function() { return docPage() !== null && settled() } },
        { name: "javascript: link cannot be opened",
          run: function() { docPage().activateLink("L3") },
          until: function() { return current().objectName === "linkDialog" && settled() },
          check: function() { check(!current().canAccept && current().link.kind === "unsupported", "unsupported " + current().link.kind) } },
        { name: "dialog closed", run: function() { stack.pop() }, until: function() { return docPage() !== null && settled() } },
        { name: "non-Markdown file link is not handed on",
          run: function() { docPage().activateLink("L4") },
          until: function() { return current().objectName === "linkDialog" && settled() },
          check: function() { check(!current().canAccept && current().link.kind === "file", "file " + current().link.kind) } },
        { name: "dialog closed again", run: function() { stack.pop() }, until: function() { return docPage() !== null && settled() } },
        { name: "source view and back",
          run: function() { docPage().toggleSource() },
          check: function() {
              var p = docPage()
              check(p.document.sourceMode && p.listView.model === p.document.sourceBlocks, "source model")
              check(renderAll(p.listView)["source"] === true, "source blocks render")
              p.toggleSource()
              check(!p.document.sourceMode && p.listView.model === p.document.blocks, "formatted again")
          } },
        { name: "reading position is saved",
          run: function() { previousPage = docPage(); docPage().goToBlock(14, 0) },
          check: function() {
              var p = docPage()
              savedTop = p.topBlock
              check(savedTop > 5, "scrolled " + savedTop)
              p.savePosition()
              check(history.position(guidePath).block === savedTop, "saved " + JSON.stringify(history.position(guidePath)))
          } },
        { name: "reopening restores the reading position",
          run: function() { markion.openQuiet([uri(guidePath)]) },
          until: function() { return docReady() && docPage() !== previousPage },
          check: function() {
              check(stack.depth === 2, "replaced, depth " + stack.depth)
              check(docPage().topBlock === savedTop, "restored " + docPage().topBlock + " want " + savedTop)
          } },
        { name: "opening while a document is open replaces it",
          run: function() { markion.openQuiet([twoPath]) },
          until: function() { return docReady() && docPage().document.path === twoPath },
          check: function() { check(stack.depth === 2, "depth " + stack.depth) } },
        { name: "block selection starts from a block",
          run: function() { docPage().startSelection(1) },
          until: function() { var p = docPage(); return p.selecting && find(p, "selectionPanel").open && !find(p, "selectionPanel").moving },
          check: function() {
              var p = docPage()
              check(p.selectionFirst === 1 && p.selectionLast === 1, "one block")
              var panel = find(p, "selectionPanel")
              check(panel.background !== null, "panel background")
          } },
        { name: "tapping another block extends the selection and copies it",
          run: function() { docPage().listView.positionViewAtIndex(0, ListView.Beginning) },
          until: settled,
          check: function() {
              var p = docPage()
              // Headless, the list has little height: only the first blocks exist as delegates.
              var item = null
              var kids = p.listView.contentItem.children
              for (var k = 0; k < kids.length && !item; k++) {
                  if (kids[k].extendSelection !== undefined && p.listView.indexAt(1, kids[k].y + 1) === 0)
                      item = kids[k]
              }
              check(item !== null, "block 0 delegate")
              check(item.selecting && !item.selected, "not yet selected")
              item.extendSelection()  // what a tap on it does
              check(p.selectionFirst === 0 && p.selectionLast === 1, "range " + p.selectionFirst + "-" + p.selectionLast)
              check(item.selected, "block 0 selected")
              p.selectionEnd = 4
              check(p.selectionFirst === 1 && p.selectionLast === 4, "forward range")
              var expected = p.document.copyRange(1, 4)
              check(expected.indexOf("\n\n") > 0, "range text " + expected)
              p.copySelection()
              check(Clipboard.text === expected, "clipboard " + Clipboard.text)
              check(!p.selecting, "selection ended")
          } },
        { name: "switching to the source view ends a selection",
          run: function() { var p = docPage(); p.startSelection(2); p.toggleSource() },
          until: settled,
          check: function() {
              var p = docPage()
              check(!p.selecting && p.selectionStart === -1, "cancelled")
              p.toggleSource()
          } },
        { name: "reading colour scheme applies to the document page",
          run: function() { markion.readingScheme = "gruvboxDark" },
          until: function() { return docReady() },
          check: function() {
              var p = docPage()
              check(Qt.colorEqual(p.backgroundColor, "#282828"), "background " + p.backgroundColor)
              check(Qt.colorEqual(p.palette.primaryColor, "#ebdbb2"), "text " + p.palette.primaryColor)
              check(p.palette.colorScheme === Theme.LightOnDark, "colour scheme")
              check(Qt.colorEqual(p.document.linkColor, "#fabd2f"), "link colour " + p.document.linkColor)
              markion.readingScheme = "solarizedLight"
              check(p.palette.colorScheme === Theme.DarkOnLight, "light colour scheme")
              check(Qt.colorEqual(p.backgroundColor, "#fdf6e3"), "light background")
              markion.readingScheme = "no-such-scheme"
              check(p.scheme.ambience === true, "unknown scheme falls back to ambience")
              check(p.backgroundColor.a === 0, "ambience is transparent")
              check(Qt.colorEqual(p.palette.primaryColor, Theme.primaryColor), "ambience text")
              markion.readingScheme = "ambience"
          } },
        { name: "missing file shows an error",
          run: function() { markion.openQuiet(["file:///nonexistent/finns-inte.md"]) },
          until: function() { var p = docPage(); return p !== null && p.document.path === "/nonexistent/finns-inte.md" && p.document.status === 3 && settled() },
          check: function() { check(docPage().document.errorString.length > 20, "error text") } },
        { name: "http URI is refused",
          run: function() { markion.openQuiet(["https://example.org/x.md"]) },
          check: function() { check(docPage().document.path === "/nonexistent/finns-inte.md", "still the previous page") } },
        { name: "back to start page with history",
          run: function() { stack.pop() },
          until: function() { return current().objectName === "startPage" && settled() },
          check: function() {
              check(history.count === 2, "history entries " + history.count)
              check(app.coverTitle === "", "cover reset")
          } },
        { name: "file picker opens with Markdown filters",
          run: function() { current().openPicker() },
          until: function() { return current().objectName !== "startPage" && settled() },
          check: function() {
              check(current().nameFilters.length === 8 && current().nameFilters[0] === "*.md", "filters " + current().nameFilters)
              check(current().showSystemFiles === false, "system files hidden")
          } },
        { name: "picker closed", run: function() { stack.pop() }, until: function() { return current().objectName === "startPage" && settled() } },
        { name: "settings page and text size",
          run: function() { stack.push(qmlDir + "pages/SettingsPage.qml") },
          until: settled,
          check: function() {
              markion.fontScale = 1.5
              check(Math.abs(markion.fontScale - 1.5) < 0.001, "font scale")
              markion.fontScale = 5
              check(Math.abs(markion.fontScale - 2.0) < 0.001, "font scale clamped")
              markion.fontScale = 1.0
              var box = find(current(), "schemeBox")
              check(box !== null && box.currentIndex === 0, "scheme box")
              markion.readingScheme = "nord"
              check(box.currentIndex === 9, "scheme index " + box.currentIndex)
              markion.readingScheme = "ambience"
              var grain = find(current(), "grainSwitch")
              check(grain !== null && grain.checked, "grain switch")
              markion.grain = false
              check(!grain.checked, "grain off")
              markion.grain = true
          } },
        { name: "about page", run: function() { stack.pop(); stack.push(qmlDir + "pages/AboutPage.qml") }, until: settled },
        { name: "text selection page",
          run: function() { stack.pop(); stack.push(qmlDir + "pages/TextPage.qml", { "text": "Åsa åt räksmörgås" }) },
          until: settled,
          check: function() {
              var area = current().textArea
              // Silica only starts press-and-hold selection in a focused editor.
              check(area.readOnly && area.focusOnClick && !area.softwareInputPanelEnabled, "selectable read-only area")
              check(area.focus, "text area has focus")
              Clipboard.text = ""
              area.select(0, 3)
              check(area.selectedText === "Åsa", "selected " + area.selectedText)
          } },
        { name: "a settled selection is on the clipboard",
          until: function() { return Clipboard.text === "Åsa" },
          check: function() { check(current().textArea.selectedText === "Åsa", "still selected") } },
        { name: "cover renders",
          run: function() { stack.pop() },
          until: settled,
          check: function() {
              var c = Qt.createComponent(qmlDir + "cover/CoverPage.qml")
              check(c.status === Component.Ready, "cover component " + c.errorString())
              var empty = c.createObject(app)
              check(empty !== null, "empty cover")
              empty.destroy()
              var o = c.createObject(app, { "title": "Titel", "fileName": "fil.md", "progress": 42 })
              check(o !== null && o.progress === 42, "document cover")
              o.destroy()
          } },
        { name: "history entries can be removed",
          check: function() {
              history.remove(0)
              check(history.count === 1, "after remove " + history.count)
              history.clear()
              check(history.count === 0, "cleared")
          } }
    ]

    function advance() {
        step++
        ticks = 0
        if (step >= steps.length) {
            success = true
            timer.stop()
            Qt.quit()
            return
        }
        stepName = steps[step].name
        if (steps[step].run)
            steps[step].run()
    }

    function fail(message) {
        console.error("FAIL " + stepName + ": " + message)
        timer.stop()
        Qt.quit()
    }

    Timer {
        id: timer
        interval: 100
        repeat: true
        running: true
        onTriggered: {
            try {
                if (driver.step < 0) {
                    driver.advance()
                    return
                }
                var s = driver.steps[driver.step]
                if (++driver.ticks > 150) {
                    driver.fail("timeout")
                    return
                }
                if (s.until && !s.until())
                    return
                if (s.check)
                    s.check()
                console.log("PASS " + s.name)
                driver.advance()
            } catch (e) {
                driver.fail(e.message || e)
            }
        }
    }
}
