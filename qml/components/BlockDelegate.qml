import QtQuick 2.6
import Sailfish.Silica 1.0

// One Markdown block (paragraph, heading, code, table, image, rule or a chunk of source).
// Press and hold for copy and text selection; links react to a tap.
ListItem {
    id: delegateRoot

    property QtObject document
    property real baseSize: Theme.fontSizeSmall
    signal linkActivated(string link)
    signal linkIndexActivated(int linkIndex)
    signal urlActivated(string url)
    signal selectText(string text)
    signal startSelection()
    signal extendSelection()

    // Selection of whole blocks (DocumentPage): while it is on, a tap anywhere on a block moves its end.
    property bool selecting: false
    property bool selected: false

    readonly property string kind: model.type
    readonly property int quoteDepth: model.quoteDepth
    readonly property bool heading: kind === "heading"
    readonly property real markerWidth: baseSize * 1.7
    readonly property real quoteStep: Theme.paddingLarge
    readonly property real textX: Theme.horizontalPageMargin + model.quoteDepth * quoteStep + Math.min(model.listDepth, 8) * markerWidth
    readonly property real topGap: model.continued ? 0
                                  : heading ? (model.level <= 2 ? Theme.paddingLarge * 1.5 : Theme.paddingLarge)
                                  : model.listDepth > 0 ? Theme.paddingSmall
                                  : kind === "source" ? 0
                                  : Theme.paddingMedium

    width: ListView.view ? ListView.view.width : 0
    contentHeight: body.y + body.height + (kind === "source" ? 0 : Theme.paddingSmall)
    highlightedColor: menuOpen ? Theme.rgba(delegateRoot.palette.highlightBackgroundColor, Theme.highlightBackgroundOpacity) : "transparent"
    openMenuOnPressAndHold: kind !== "rule" && !selecting

    function copy() {
        Clipboard.text = document.copyText(index)
        Notices.show(qsTr("Copied to clipboard"), Notice.Short)
    }

    menu: Component {
        ContextMenu {
            MenuItem {
                text: delegateRoot.kind === "code" ? qsTr("Copy code")
                    : delegateRoot.kind === "table" ? qsTr("Copy table")
                    : delegateRoot.kind === "image" ? qsTr("Copy image description")
                    : qsTr("Copy text")
                onClicked: delegateRoot.copy()
            }
            MenuItem {
                text: qsTr("Select from here")
                onClicked: delegateRoot.startSelection()
            }
            MenuItem {
                text: qsTr("Select text")
                visible: delegateRoot.kind !== "image"
                onClicked: delegateRoot.selectText(delegateRoot.document.copyText(index))
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: delegateRoot.selected
        color: Theme.rgba(delegateRoot.palette.highlightBackgroundColor, Theme.highlightBackgroundOpacity)
    }

    // Quote bars
    Repeater {
        model: Math.min(delegateRoot.quoteDepth, 8)
        Rectangle {
            x: Theme.horizontalPageMargin + index * delegateRoot.quoteStep
            y: 0
            width: Math.max(2, Math.round(Theme.paddingSmall / 2))
            height: delegateRoot.contentHeight
            color: Theme.rgba(delegateRoot.palette.highlightColor, 0.5)
        }
    }

    // List marker or task check box
    Label {
        visible: model.marker !== "" && model.task < 0
        x: delegateRoot.textX - delegateRoot.markerWidth
        y: body.y
        width: delegateRoot.markerWidth - Theme.paddingSmall
        horizontalAlignment: Text.AlignRight
        text: model.marker
        textFormat: Text.PlainText
        font.pixelSize: delegateRoot.baseSize
        color: delegateRoot.palette.highlightColor
    }
    Rectangle {
        visible: model.task >= 0
        width: Math.round(delegateRoot.baseSize * 0.75)
        height: width
        x: delegateRoot.textX - delegateRoot.markerWidth + (delegateRoot.markerWidth - Theme.paddingSmall - width) / 2
        y: body.y + Math.max(0, (delegateRoot.baseSize * 1.3 - height) / 2)
        radius: Math.round(width / 6)
        color: "transparent"
        border.width: Math.max(2, Math.round(width / 10))
        border.color: delegateRoot.palette.highlightColor
        Rectangle {
            anchors.centerIn: parent
            width: Math.round(parent.width * 0.5)
            height: width
            radius: Math.round(width / 6)
            color: delegateRoot.palette.highlightColor
            visible: model.task === 1
        }
    }

    Loader {
        id: body
        x: delegateRoot.textX
        y: delegateRoot.topGap
        width: Math.max(1, delegateRoot.width - x - Theme.horizontalPageMargin)
        sourceComponent: delegateRoot.kind === "code" ? codeView
                       : delegateRoot.kind === "table" ? tableView
                       : delegateRoot.kind === "rule" ? ruleView
                       : delegateRoot.kind === "image" ? imageView
                       : textView
    }

    Component {
        id: textView
        Label {
            width: body.width
            text: model.html
            textFormat: Text.RichText
            wrapMode: Text.Wrap
            font.family: delegateRoot.kind === "source" ? "monospace" : Theme.fontFamily
            font.bold: delegateRoot.heading
            font.pixelSize: !delegateRoot.heading ? (delegateRoot.kind === "source" ? delegateRoot.baseSize * 0.9 : delegateRoot.baseSize)
                          : delegateRoot.baseSize * [1.75, 1.75, 1.45, 1.25, 1.1, 1.0, 0.95][Math.min(model.level, 6)]
            color: delegateRoot.heading ? (model.level >= 6 ? delegateRoot.palette.secondaryHighlightColor : delegateRoot.palette.highlightColor)
                 : model.task === 1 ? delegateRoot.palette.secondaryColor
                 : delegateRoot.palette.primaryColor
            onLinkActivated: delegateRoot.linkActivated(link)
        }
    }

    Component {
        id: codeView
        Rectangle {
            width: body.width
            height: codeColumn.height
            color: Theme.rgba(delegateRoot.palette.highlightBackgroundColor, 0.15)
            radius: model.continued ? 0 : Theme.paddingSmall
            Column {
                id: codeColumn
                width: parent.width
                Item {
                    width: parent.width
                    height: visible ? Theme.itemSizeExtraSmall : Theme.paddingSmall
                    visible: !model.continued
                    Label {
                        anchors {
                            left: parent.left; leftMargin: Theme.paddingMedium
                            right: copyButton.left
                            verticalCenter: parent.verticalCenter
                        }
                        text: model.language
                        textFormat: Text.PlainText
                        truncationMode: TruncationMode.Fade
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: delegateRoot.palette.secondaryHighlightColor
                    }
                    IconButton {
                        id: copyButton
                        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                        icon.source: "image://theme/icon-m-clipboard"
                        onClicked: delegateRoot.copy()
                    }
                }
                SilicaFlickable {
                    id: codeFlick
                    width: parent.width
                    height: codeLabel.height + Theme.paddingMedium
                    contentWidth: codeLabel.width + 2 * Theme.paddingMedium
                    contentHeight: height
                    flickableDirection: Flickable.HorizontalFlick
                    interactive: contentWidth > width
                    clip: interactive
                    Label {
                        id: codeLabel
                        x: Theme.paddingMedium
                        width: model.wrapLines ? codeFlick.width - 2 * Theme.paddingMedium : implicitWidth
                        text: model.html
                        textFormat: Text.RichText
                        wrapMode: model.wrapLines ? Text.WrapAnywhere : Text.NoWrap
                        font.family: "monospace"
                        font.pixelSize: delegateRoot.baseSize * 0.9
                        color: delegateRoot.palette.primaryColor
                    }
                    HorizontalScrollDecorator { }
                }
            }
        }
    }

    Component {
        id: tableView
        MarkdownTable {
            width: body.width
            rows: model.rows
            fontSize: delegateRoot.baseSize
            textColor: delegateRoot.palette.primaryColor
            headerColor: delegateRoot.palette.highlightColor
            lineColor: Theme.rgba(delegateRoot.palette.secondaryColor, 0.6)
            headerBackground: Theme.rgba(delegateRoot.palette.highlightBackgroundColor, 0.15)
            onLinkActivated: delegateRoot.linkActivated(link)
        }
    }

    Component {
        id: ruleView
        Item {
            width: body.width
            height: Theme.paddingLarge
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: Math.max(1, Math.round(Theme.paddingSmall / 3))
                color: Theme.rgba(delegateRoot.palette.secondaryColor, 0.6)
            }
        }
    }

    Component {
        id: imageView
        Item {
            id: imageItem
            readonly property bool local: model.imageState === 0
            readonly property bool shown: local && image.status !== Image.Error
            width: body.width
            height: shown ? Math.max(image.height, image.status === Image.Loading ? Theme.itemSizeLarge : 0) : placeholder.height

            Image {
                id: image
                visible: imageItem.shown
                source: imageItem.local ? model.imageUrl : ""
                asynchronous: true
                cache: false
                smooth: true
                fillMode: Image.PreserveAspectFit
                // Decoded no larger than the screen: a huge photo never costs more memory than that.
                sourceSize.width: Math.max(Screen.width, Screen.height)
                width: Math.min(parent.width, implicitWidth * Theme.pixelRatio)
                height: implicitWidth > 0 ? width * implicitHeight / implicitWidth : 0
            }
            BusyIndicator {
                anchors.centerIn: parent
                size: BusyIndicatorSize.Small
                running: imageItem.local && image.status === Image.Loading
            }
            MouseArea {
                anchors.fill: image
                enabled: imageItem.shown && model.imageLink >= 0
                onClicked: delegateRoot.linkIndexActivated(model.imageLink)
            }

            BackgroundItem {
                id: placeholder
                visible: !imageItem.shown
                width: parent.width
                height: placeholderColumn.height + 2 * Theme.paddingMedium
                enabled: model.imageState === 2 || model.imageLink >= 0
                onClicked: {
                    if (model.imageLink >= 0)
                        delegateRoot.linkIndexActivated(model.imageLink)
                    else
                        delegateRoot.urlActivated(model.imageTarget)
                }
                Rectangle {
                    anchors.fill: parent
                    color: "transparent"
                    radius: Theme.paddingSmall
                    border.width: 1
                    border.color: Theme.rgba(delegateRoot.palette.secondaryColor, 0.5)
                }
                Column {
                    id: placeholderColumn
                    x: Theme.paddingMedium
                    y: Theme.paddingMedium
                    width: parent.width - 2 * Theme.paddingMedium
                    Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: delegateRoot.palette.secondaryHighlightColor
                        text: model.imageState === 2 ? qsTr("Remote image not loaded. Tap to open it in the browser.")
                            : model.imageState === 3 ? qsTr("Image format or location not supported")
                            : model.imageState === 0 ? qsTr("The image could not be shown")
                            : qsTr("Image not found")
                    }
                    Label {
                        width: parent.width
                        visible: text !== ""
                        wrapMode: Text.Wrap
                        text: model.imageAlt
                        textFormat: Text.PlainText
                        font.pixelSize: delegateRoot.baseSize
                        color: delegateRoot.palette.primaryColor
                    }
                    Label {
                        width: parent.width
                        wrapMode: Text.WrapAnywhere
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        text: model.imageTarget
                        textFormat: Text.PlainText
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: delegateRoot.palette.secondaryColor
                    }
                }
            }
        }
    }

    // Above links, code and tables while selecting, so a tap only moves the selection.
    MouseArea {
        anchors.fill: parent
        z: 100
        enabled: delegateRoot.selecting
        onClicked: delegateRoot.extendSelection()
    }
}
