import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    objectName: "contentsPage"
    allowedOrientations: Orientation.All

    GrainOverlay { }

    property var headings: []
    property int currentBlock: 0
    signal selected(int block)

    // The section the reader is in: the last heading at or above the current block.
    readonly property int currentIndex: {
        var found = -1
        for (var i = 0; i < headings.length; i++) {
            if (headings[i].block <= currentBlock)
                found = i
            else
                break
        }
        return found
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: page.headings
        header: PageHeader { title: qsTr("Contents") }

        delegate: BackgroundItem {
            id: entry
            readonly property int level: modelData.level
            height: Math.max(Theme.itemSizeSmall, label.height + 2 * Theme.paddingSmall)
            highlighted: down || index === page.currentIndex
            onClicked: {
                page.selected(modelData.block)
                pageStack.pop()
            }
            Label {
                id: label
                anchors.verticalCenter: parent.verticalCenter
                x: Theme.horizontalPageMargin + Math.min(entry.level - 1, 5) * Theme.paddingLarge
                width: parent.width - x - Theme.horizontalPageMargin
                text: modelData.title
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                font.pixelSize: entry.level <= 1 ? Theme.fontSizeMedium : Theme.fontSizeSmall
                font.bold: entry.level <= 1
                color: entry.highlighted ? Theme.highlightColor : (entry.level <= 2 ? Theme.primaryColor : Theme.secondaryColor)
            }
        }

        Component.onCompleted: {
            if (page.currentIndex > 0)
                positionViewAtIndex(page.currentIndex, ListView.Center)
        }

        VerticalScrollDecorator { }
    }
}
