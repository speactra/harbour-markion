import QtQuick 2.6
import Sailfish.Silica 1.0
import Markion 1.0
import "../components"
import "../js/Schemes.js" as Schemes

Page {
    id: page
    objectName: "documentPage"
    allowedOrientations: Orientation.All

    property alias document: doc
    property alias listView: list
    property alias searchInput: searchField
    property string path
    property string fragment
    property bool searching: false
    property bool restored: false
    readonly property real baseSize: Theme.fontSizeSmall * markion.fontScale
    readonly property bool ready: doc.status === MarkdownDocument.Ready
    property int topBlock: 0

    // Selection of whole blocks for copying: from the block it was started on to the last block tapped.
    property bool selecting: false
    property int selectionStart: -1
    property int selectionEnd: -1
    readonly property int selectionFirst: Math.min(selectionStart, selectionEnd)
    readonly property int selectionLast: Math.max(selectionStart, selectionEnd)

    // Reading colours (Settings): the page background and the palette of everything on this page.
    readonly property var scheme: Schemes.get(markion.readingScheme)
    backgroundColor: scheme.ambience ? "transparent" : scheme.background
    palette.colorScheme: scheme.ambience ? Theme.colorScheme : (scheme.dark ? Theme.LightOnDark : Theme.DarkOnLight)
    palette.primaryColor: scheme.ambience ? Theme.primaryColor : scheme.text
    palette.secondaryColor: scheme.ambience ? Theme.secondaryColor : scheme.secondary
    palette.highlightColor: scheme.ambience ? Theme.highlightColor : scheme.accent
    palette.secondaryHighlightColor: scheme.ambience ? Theme.secondaryHighlightColor : scheme.code
    palette.highlightBackgroundColor: scheme.ambience ? Theme.highlightBackgroundColor : scheme.selection
    palette.highlightDimmerColor: scheme.ambience ? Theme.highlightDimmerColor : scheme.match

    GrainOverlay { }

    MarkdownDocument {
        id: doc
        linkColor: page.palette.highlightColor
        codeColor: page.palette.secondaryHighlightColor
        matchColor: page.palette.highlightDimmerColor
        currentMatchColor: page.palette.highlightBackgroundColor
        matchTextColor: page.palette.primaryColor
        onStatusChanged: {
            if (status === MarkdownDocument.Ready) {
                history.touch(path, title)
                if (notice !== "")
                    Notices.show(notice, Notice.Long)
                restoreTimer.restart()
            } else if (status === MarkdownDocument.Error) {
                history.refresh()
            }
        }
    }

    Component.onCompleted: doc.load(path)

    onStatusChanged: {
        if (status === PageStatus.Active)
            updateCover()
        else if (status === PageStatus.Deactivating)
            savePosition()
    }

    Connections {
        target: Qt.application
        onStateChanged: {
            if (Qt.application.state !== Qt.ApplicationActive)
                page.savePosition()
        }
    }

    // Positioning waits one turn of the event loop so the list has its new model.
    Timer {
        id: restoreTimer
        interval: 0
        onTriggered: page.restorePosition()
    }

    function restorePosition() {
        if (fragment !== "") {
            var block = doc.blockForAnchor(fragment)
            if (block >= 0) {
                goToBlock(block, 0)
                restored = true
                return
            }
            Notices.show(qsTr("The section “%1” was not found in this document.").arg(fragment), Notice.Long)
        }
        var pos = history.position(doc.path)
        if (pos.block !== undefined) {
            if (pos.sourceMode !== doc.sourceMode && doc.formattedAvailable)
                doc.sourceMode = pos.sourceMode
            goToBlock(pos.block, pos.offset)
        }
        restored = true
    }

    function goToBlock(block, offset) {
        if (block < 0 || block >= list.count)
            return
        list.cancelFlick()
        list.positionViewAtIndex(block, ListView.Beginning)
        if (offset > 0) {
            var item = list.itemAt(1, list.contentY + 1)
            if (item)
                list.contentY += Math.min(0.99, offset) * item.height
        }
        updateTop()
    }

    function goToMatch(block) {
        if (block < 0)
            return
        list.cancelFlick()
        list.positionViewAtIndex(block, ListView.Contain)
        updateTop()
    }

    function currentPosition() {
        var y = list.contentY + 1
        var index = list.indexAt(1, y)
        if (index < 0)
            return { "block": 0, "offset": 0 }
        var item = list.itemAt(1, y)
        return { "block": index, "offset": item && item.height > 0 ? Math.max(0, (list.contentY - item.y) / item.height) : 0 }
    }

    function savePosition() {
        if (!ready || !restored)
            return
        var p = currentPosition()
        history.setPosition(doc.path, p.block, p.offset, doc.sourceMode)
    }

    function updateTop() {
        var index = list.indexAt(1, list.contentY + 1)
        topBlock = index < 0 ? 0 : index
        if (status === PageStatus.Active)
            updateCover()
    }

    function updateCover() {
        window.coverTitle = doc.title !== "" ? doc.title : doc.fileName
        window.coverFile = doc.fileName
        if (!ready || list.count === 0)
            window.coverProgress = -1
        else if (list.atYEnd)
            window.coverProgress = 100
        else
            window.coverProgress = Math.round(100 * topBlock / list.count)
    }

    function toggleSource() {
        // The two views have different blocks: keep the same relative place.
        var fraction = list.count > 0 ? topBlock / list.count : 0
        doc.sourceMode = !doc.sourceMode
        goToBlock(Math.floor(fraction * list.count), 0)
    }

    function activateLink(token) {
        followLink(doc.resolveLink(token))
    }

    function followLink(link) {
        if (link.kind === "anchor") {
            if (doc.sourceMode && doc.formattedAvailable)
                doc.sourceMode = false
            if (link.block >= 0)
                goToBlock(link.block, 0)
            else
                Notices.show(qsTr("The section “%1” was not found in this document.").arg(link.fragment), Notice.Long)
        } else if (link.kind === "document") {
            savePosition()
            window.openLinkedDocument(link.path, link.fragment)
        } else if (link.kind === "missing") {
            Notices.show(qsTr("The linked file was not found: %1").arg(link.path), Notice.Long)
        } else {
            pageStack.push(Qt.resolvedUrl("LinkDialog.qml"), { "link": link })
        }
    }

    function openContents() {
        var contents = pageStack.push(Qt.resolvedUrl("ContentsPage.qml"),
                                      { "headings": doc.headings, "currentBlock": page.topBlock })
        contents.selected.connect(function(block) { page.goToBlock(block, 0) })
    }

    function startSelection(block) {
        selectionStart = block
        selectionEnd = block
        selecting = true
    }

    function cancelSelection() {
        selecting = false
        selectionStart = -1
        selectionEnd = -1
    }

    function copySelection() {
        Clipboard.text = doc.copyRange(selectionFirst, selectionLast)
        Notices.show(qsTr("Copied to clipboard"), Notice.Short)
        cancelSelection()
    }

    function selectTextOfSelection() {
        var text = doc.copyRange(selectionFirst, selectionLast)
        cancelSelection()
        pageStack.push(Qt.resolvedUrl("TextPage.qml"), { "text": text })
    }

    Connections {
        target: doc
        // Block numbers change with the view or a reload.
        onSourceModeChanged: page.cancelSelection()
        onStatusChanged: page.cancelSelection()
    }

    function openSearch() {
        searching = true
        searchField.forceActiveFocus()
    }

    function closeSearch() {
        searching = false
        searchField.text = ""
        doc.searchText = ""
        searchField.focus = false
    }

    function nextMatch() { goToMatch(doc.nextMatch()) }
    function previousMatch() { goToMatch(doc.previousMatch()) }

    Timer {
        id: searchTimer
        interval: 300
        onTriggered: {
            doc.searchText = searchField.text
            if (doc.matchCount > 0)
                page.goToMatch(doc.firstMatchFrom(page.topBlock))
        }
    }

    Column {
        id: searchBar
        width: parent.width
        visible: page.searching
        height: visible ? implicitHeight : 0

        SearchField {
            id: searchField
            width: parent.width
            placeholderText: qsTr("Find in document")
            canHide: true
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
            onHideClicked: page.closeSearch()
            onTextChanged: searchTimer.restart()
            EnterKey.iconSource: "image://theme/icon-m-enter-next"
            EnterKey.onClicked: {
                searchTimer.stop()
                if (doc.searchText !== text) {
                    doc.searchText = text
                    page.goToMatch(doc.firstMatchFrom(page.topBlock))
                } else {
                    page.nextMatch()
                }
                focus = false
            }
        }
        Item {
            width: parent.width
            height: Theme.itemSizeSmall
            Label {
                anchors {
                    left: parent.left; leftMargin: Theme.horizontalPageMargin
                    right: previousButton.left
                    verticalCenter: parent.verticalCenter
                }
                font.pixelSize: Theme.fontSizeSmall
                color: palette.secondaryHighlightColor
                truncationMode: TruncationMode.Fade
                text: doc.searchText === "" ? ""
                    : doc.matchCount === 0 ? qsTr("No matches")
                    : doc.currentMatch < 0 ? (doc.matchCount === 1 ? qsTr("1 match") : qsTr("%1 matches").arg(doc.matchCount))
                    : qsTr("%1 of %2").arg(doc.currentMatch + 1).arg(doc.matchCount)
            }
            IconButton {
                id: previousButton
                anchors { right: nextButton.left; verticalCenter: parent.verticalCenter }
                icon.source: "image://theme/icon-m-up"
                enabled: doc.matchCount > 0
                onClicked: page.previousMatch()
            }
            IconButton {
                id: nextButton
                anchors { right: parent.right; rightMargin: Theme.horizontalPageMargin - Theme.paddingMedium; verticalCenter: parent.verticalCenter }
                icon.source: "image://theme/icon-m-down"
                enabled: doc.matchCount > 0
                onClicked: page.nextMatch()
            }
        }
    }

    SilicaListView {
        id: list
        anchors { top: searchBar.bottom; left: parent.left; right: parent.right; bottom: parent.bottom
                  bottomMargin: selectionPanel.visibleSize }
        clip: page.searching
        model: doc.sourceMode ? doc.sourceBlocks : doc.blocks
        cacheBuffer: page.height
        onContentYChanged: page.updateTop()
        onAtYEndChanged: page.updateTop()

        header: PageHeader {
            title: doc.title !== "" ? doc.title : doc.fileName
            description: doc.sourceMode ? qsTr("Markdown source") : (doc.title !== "" ? doc.fileName : "")
        }

        footer: Item { width: 1; height: Theme.paddingLarge * 2 }

        PullDownMenu {
            busy: doc.status === MarkdownDocument.Loading
            MenuItem {
                text: qsTr("Go to end")
                visible: page.ready && list.count > 0
                onClicked: list.scrollToBottom()
            }
            MenuItem {
                text: qsTr("Appearance")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
            MenuItem {
                text: doc.sourceMode ? qsTr("Show formatted") : qsTr("Show Markdown source")
                visible: page.ready && doc.formattedAvailable && !doc.empty
                onClicked: page.toggleSource()
            }
            MenuItem {
                text: qsTr("Reload")
                visible: doc.status === MarkdownDocument.Error || page.ready
                onClicked: {
                    page.savePosition()
                    page.restored = false
                    page.fragment = ""
                    doc.reload()
                }
            }
            MenuItem {
                text: qsTr("Contents")
                visible: page.ready && !doc.sourceMode && doc.headings.length > 0
                onClicked: page.openContents()
            }
            MenuItem {
                text: qsTr("Find in document")
                visible: page.ready && !doc.empty
                onClicked: page.openSearch()
            }
        }

        PushUpMenu {
            visible: page.ready && list.count > 0
            MenuItem {
                text: qsTr("Contents")
                visible: !doc.sourceMode && doc.headings.length > 0
                onClicked: page.openContents()
            }
            MenuItem {
                text: qsTr("Go to top")
                onClicked: list.scrollToTop()
            }
        }

        delegate: BlockDelegate {
            document: doc
            baseSize: page.baseSize
            onLinkActivated: page.activateLink(link)
            onLinkIndexActivated: page.followLink(doc.resolveLinkIndex(linkIndex))
            onUrlActivated: page.followLink(doc.resolveHref(url))
            onSelectText: pageStack.push(Qt.resolvedUrl("TextPage.qml"), { "text": text })
            selecting: page.selecting
            selected: page.selecting && index >= page.selectionFirst && index <= page.selectionLast
            onStartSelection: page.startSelection(index)
            onExtendSelection: page.selectionEnd = index
        }

        BusyLabel {
            running: doc.status === MarkdownDocument.Loading
            text: qsTr("Opening document")
        }

        ViewPlaceholder {
            enabled: doc.status === MarkdownDocument.Error
            text: qsTr("Cannot open document")
            hintText: doc.errorString
        }

        ViewPlaceholder {
            enabled: page.ready && doc.empty
            text: qsTr("This document is empty")
        }

        VerticalScrollDecorator { }
    }

    DockedPanel {
        id: selectionPanel
        objectName: "selectionPanel"
        width: parent.width
        height: panelColumn.height + 2 * Theme.paddingMedium
        dock: Dock.Bottom
        modal: false
        // Opaque, so the document scrolling behind it never shows through the panel's text.
        background: Rectangle {
            color: page.scheme.ambience ? Theme.rgba(page.palette.overlayBackgroundColor, 1) : page.scheme.background
            Rectangle {
                anchors.fill: parent
                color: Theme.rgba(page.palette.highlightBackgroundColor, 0.15)
            }
            Rectangle {
                width: parent.width
                height: Math.max(1, Math.round(Theme.pixelRatio))
                color: Theme.rgba(page.palette.highlightColor, 0.5)
            }
        }
        // The panel can also be swiped away: that ends the selection.
        onOpenChanged: if (!open && page.selecting) page.cancelSelection()
        Connections {
            target: page
            onSelectingChanged: page.selecting ? selectionPanel.show() : selectionPanel.hide()
        }

        Column {
            id: panelColumn
            y: Theme.paddingMedium
            width: parent.width
            spacing: Theme.paddingSmall

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                truncationMode: TruncationMode.Fade
                font.pixelSize: Theme.fontSizeSmall
                color: palette.highlightColor
                text: {
                    var n = page.selectionLast - page.selectionFirst + 1
                    return n === 1 ? qsTr("1 block selected") : qsTr("%1 blocks selected").arg(n)
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: palette.secondaryColor
                text: qsTr("Tap another block to select up to it.")
            }
            Row {
                id: panelButtons
                x: Theme.horizontalPageMargin
                spacing: Theme.paddingMedium
                readonly property real buttonWidth: (panelColumn.width - 2 * x - 2 * spacing) / 3
                Button {
                    text: qsTr("Copy")
                    preferredWidth: panelButtons.buttonWidth
                    onClicked: page.copySelection()
                }
                Button {
                    text: qsTr("Select text")
                    preferredWidth: panelButtons.buttonWidth
                    onClicked: page.selectTextOfSelection()
                }
                Button {
                    text: qsTr("Cancel")
                    preferredWidth: panelButtons.buttonWidth
                    onClicked: page.cancelSelection()
                }
            }
        }
    }
}
