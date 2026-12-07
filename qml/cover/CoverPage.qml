import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

CoverBackground {
    // Set by the window; the cover never reaches into the app's pages.
    property string title
    property string fileName
    property int progress: -1

    GrainOverlay { }
    CoverPlaceholder {
        visible: title === ""
        text: "Markion"
        icon.source: "/usr/share/icons/hicolor/86x86/apps/harbour-markion.png"
    }

    Column {
        visible: title !== ""
        x: Theme.paddingLarge
        y: Theme.paddingLarge
        width: parent.width - 2 * x
        spacing: Theme.paddingSmall

        Label {
            text: "Markion"
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
        Label {
            width: parent.width
            text: title
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 5
            elide: Text.ElideRight
            font.pixelSize: Theme.fontSizeMedium
            color: Theme.primaryColor
        }
        Label {
            width: parent.width
            visible: fileName !== "" && fileName !== title
            text: fileName
            textFormat: Text.PlainText
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
        }
    }

    Label {
        visible: title !== "" && progress >= 0
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Theme.paddingLarge * 2 }
        text: qsTr("%1 %").arg(progress)
        font.pixelSize: Theme.fontSizeLarge
        color: Theme.highlightColor
    }
}
