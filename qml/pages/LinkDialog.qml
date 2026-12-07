import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

// Shows where a link goes before anything leaves the app. Only http(s) and mailto links can be opened, and only
// when the user accepts; everything else can just be copied.
Dialog {
    id: dialog
    objectName: "linkDialog"
    allowedOrientations: Orientation.All

    GrainOverlay { }

    property var link: ({})
    readonly property bool external: link.kind === "external"
    readonly property bool mail: external && String(link.url || "").toLowerCase().indexOf("mailto:") === 0

    canAccept: external
    onAccepted: Qt.openUrlExternally(link.url)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            DialogHeader {
                acceptText: dialog.mail ? qsTr("Write email") : qsTr("Open")
                cancelText: dialog.external ? qsTr("Cancel") : qsTr("Back")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                color: Theme.highlightColor
                font.pixelSize: Theme.fontSizeLarge
                text: dialog.mail ? qsTr("Write an email to this address?")
                    : dialog.external ? qsTr("Open this link in the browser?")
                    : dialog.link.kind === "file" ? qsTr("Markion opens only Markdown files")
                    : dialog.link.kind === "unsupported" ? qsTr("This kind of link is not supported")
                    : qsTr("This link is not valid")
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.WrapAnywhere
                textFormat: Text.PlainText
                text: dialog.link.display || ""
                font.pixelSize: Theme.fontSizeSmall
            }

            DetailItem {
                visible: dialog.external && !dialog.mail && (dialog.link.host || "") !== ""
                label: qsTr("Website")
                value: dialog.link.host || ""
            }

            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                visible: dialog.link.kind === "file"
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: qsTr("The link points to a folder or to a file that is not Markdown. Markion does not hand files to other apps.")
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Copy link")
                visible: (dialog.link.display || "") !== ""
                onClicked: {
                    Clipboard.text = dialog.external ? dialog.link.url : dialog.link.display
                    Notices.show(qsTr("Copied to clipboard"), Notice.Short)
                }
            }
        }
        VerticalScrollDecorator { }
    }
}
