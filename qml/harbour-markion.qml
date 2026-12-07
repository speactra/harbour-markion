import QtQuick 2.6
import Sailfish.Silica 1.0
import "pages"
import "cover"

ApplicationWindow {
    id: window

    // Shown by the cover.
    property string coverTitle: ""
    property string coverFile: ""
    property int coverProgress: -1

    initialPage: Component { StartPage { } }
    cover: Component {
        CoverPage {
            title: window.coverTitle
            fileName: window.coverFile
            progress: window.coverProgress
        }
    }
    allowedOrientations: Orientation.All

    Component { id: documentPage; DocumentPage { } }

    function startPage() {
        return pageStack.find(function(page) { return page.objectName === "startPage" })
    }

    // Opens a document from the file picker, the history or another app: it replaces whatever is open.
    function openDocument(input) {
        var path = markion.localPath(input)
        if (!path) {
            Notices.show(qsTr("Only local files can be opened."), Notice.Long)
            return
        }
        if (pageStack.busy)
            pageStack.completeAnimation()
        var start = startPage()
        if (start && pageStack.currentPage !== start)
            pageStack.replaceAbove(start, documentPage, { "path": path })
        else
            pageStack.push(documentPage, { "path": path })
    }

    // Follows a link to another document: pushed, so back navigation returns to the linking document.
    function openLinkedDocument(path, fragment) {
        if (pageStack.busy)
            pageStack.completeAnimation()
        pageStack.push(documentPage, { "path": path, "fragment": fragment || "" })
    }

    function handlePending() {
        var files = markion.takePending()
        if (files.length > 0)
            openDocument(files[0])
    }

    Connections {
        target: markion
        onActivateRequested: window.activate()
        onOpenRequested: window.handlePending()
    }

    // A file given at start is opened once the start page is on the stack (one turn later).
    Timer {
        id: startupOpen
        interval: 0
        onTriggered: window.handlePending()
    }
    Component.onCompleted: startupOpen.start()
}
