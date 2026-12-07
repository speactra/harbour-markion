import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"
import "../js/Schemes.js" as Schemes

// The plain text of a block, selectable with the system's selection handles.
Page {
    id: page
    allowedOrientations: Orientation.All

    property string text
    property alias textArea: area

    // Same reading colours as the document.
    readonly property var scheme: Schemes.get(markion.readingScheme)
    backgroundColor: scheme.ambience ? "transparent" : scheme.background
    palette.colorScheme: scheme.ambience ? Theme.colorScheme : (scheme.dark ? Theme.LightOnDark : Theme.DarkOnLight)
    palette.primaryColor: scheme.ambience ? Theme.primaryColor : scheme.text
    palette.secondaryColor: scheme.ambience ? Theme.secondaryColor : scheme.secondary
    palette.highlightColor: scheme.ambience ? Theme.highlightColor : scheme.accent
    palette.secondaryHighlightColor: scheme.ambience ? Theme.secondaryHighlightColor : scheme.code
    palette.highlightBackgroundColor: scheme.ambience ? Theme.highlightBackgroundColor : scheme.selection
    palette.highlightDimmerColor: scheme.ambience ? Theme.highlightDimmerColor : scheme.match

    // Silica starts a selection (press and hold) only in a focused text area, and a read-only one is not
    // focused by a tap: focus it as soon as the page is shown, with no keyboard.
    onStatusChanged: {
        if (status === PageStatus.Active)
            area.forceActiveFocus()
    }

    GrainOverlay { }

    // Silica puts a selection on the clipboard as it is made; once the selection settles, make sure the
    // clipboard holds it and say so.
    Timer {
        id: copyTimer
        interval: 800
        onTriggered: {
            if (area.selectedText === "")
                return
            Clipboard.text = area.selectedText
            Notices.show(qsTr("Selection copied"), Notice.Short)
        }
    }
    Connections {
        target: area
        onSelectedTextChanged: copyTimer.restart()
    }

    SilicaFlickable {
        id: flickable
        anchors { fill: parent; bottomMargin: buttonBar.height }
        clip: true
        contentHeight: column.height

        Column {
            id: column
            width: parent.width

            PageHeader { title: qsTr("Select text") }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeExtraSmall
                color: palette.secondaryHighlightColor
                text: qsTr("Press and hold a word to select it, then drag the handles. Keep holding to select the line, then everything. Selected text is copied automatically.")
            }

            TextArea {
                id: area
                width: parent.width
                readOnly: true
                focusOnClick: true
                softwareInputPanelEnabled: false
                text: page.text
                font.pixelSize: Theme.fontSizeSmall * markion.fontScale
                labelVisible: false
            }
        }
        VerticalScrollDecorator { }
    }

    // Always within reach, wherever the selection is.
    Item {
        id: buttonBar
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: Theme.itemSizeLarge

        Row {
            id: buttons
            x: Theme.horizontalPageMargin
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.paddingMedium
            readonly property real buttonWidth: (buttonBar.width - 2 * x - spacing) / 2
            Button {
                text: qsTr("Copy all")
                preferredWidth: buttons.buttonWidth
                onClicked: {
                    Clipboard.text = page.text
                    Notices.show(qsTr("Copied to clipboard"), Notice.Short)
                }
            }
            Button {
                text: qsTr("Copy selection")
                preferredWidth: buttons.buttonWidth
                enabled: area.selectedText !== ""
                onClicked: {
                    copyTimer.stop()
                    Clipboard.text = area.selectedText
                    Notices.show(qsTr("Copied to clipboard"), Notice.Short)
                }
            }
        }
    }
}
