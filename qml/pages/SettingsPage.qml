import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"
import "../js/Schemes.js" as Schemes

Page {
    id: page
    allowedOrientations: Orientation.All

    readonly property var scheme: Schemes.get(markion.readingScheme)

    function schemeName(id) {
        switch (id) {
        case "paper": return qsTr("Paper")
        case "sepia": return qsTr("Sepia")
        case "night": return qsTr("Night")
        case "black": return qsTr("Black")
        case "gruvboxDark": return qsTr("Gruvbox dark")
        case "gruvboxLight": return qsTr("Gruvbox light")
        case "solarizedDark": return qsTr("Solarized dark")
        case "solarizedLight": return qsTr("Solarized light")
        case "nord": return qsTr("Nord")
        case "dracula": return qsTr("Dracula")
        default: return qsTr("Ambience")
        }
    }

    GrainOverlay { }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            PageHeader { title: qsTr("Appearance") }

            // How a document looks with the current choices.
            Rectangle {
                id: preview
                objectName: "schemePreview"
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                height: sample.height + 2 * Theme.paddingLarge
                radius: Theme.paddingSmall
                color: page.scheme.ambience ? Theme.rgba(Theme.highlightBackgroundColor, 0.1) : page.scheme.background
                border.width: 1
                border.color: Theme.rgba(page.scheme.ambience ? Theme.secondaryColor : page.scheme.secondary, 0.4)

                readonly property real size: Theme.fontSizeSmall * slider.value / 100

                Column {
                    id: sample
                    x: Theme.paddingLarge
                    y: Theme.paddingLarge
                    width: parent.width - 2 * x
                    spacing: Theme.paddingSmall

                    Label {
                        width: parent.width
                        text: qsTr("Heading")
                        font.pixelSize: preview.size * 1.4
                        font.bold: true
                        color: page.scheme.ambience ? Theme.highlightColor : page.scheme.accent
                    }
                    Label {
                        width: parent.width
                        wrapMode: Text.Wrap
                        font.pixelSize: preview.size
                        textFormat: Text.StyledText
                        linkColor: page.scheme.ambience ? Theme.highlightColor : page.scheme.accent
                        color: page.scheme.ambience ? Theme.primaryColor : page.scheme.text
                        text: qsTr("The quick brown fox jumps over the lazy dog.") + " <a href=\"#\">" + qsTr("A link") + "</a>"
                    }
                    Label {
                        width: parent.width
                        truncationMode: TruncationMode.Fade
                        font.pixelSize: preview.size
                        font.family: "monospace"
                        color: page.scheme.ambience ? Theme.secondaryHighlightColor : page.scheme.code
                        text: "let answer = 42"
                    }
                }
            }

            SectionHeader { text: qsTr("Text") }

            Slider {
                id: slider
                width: parent.width
                label: qsTr("Text size")
                minimumValue: 70
                maximumValue: 200
                stepSize: 5
                value: Math.round(markion.fontScale * 100)
                valueText: qsTr("%1 %").arg(Math.round(value))
                onDownChanged: {
                    if (!down)
                        markion.fontScale = value / 100
                }
            }

            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: qsTr("Reset")
                enabled: Math.round(slider.value) !== 100
                onClicked: {
                    slider.value = 100
                    markion.fontScale = 1.0
                }
            }

            SectionHeader { text: qsTr("Colours") }

            ComboBox {
                id: schemeBox
                objectName: "schemeBox"
                width: parent.width
                label: qsTr("Colour scheme")
                description: qsTr("Background and text colours of documents. Ambience follows the system theme.")
                // ComboBox writes currentIndex itself, so it follows the setting explicitly.
                function sync() { currentIndex = Schemes.indexOf(markion.readingScheme) }
                Component.onCompleted: sync()
                Connections {
                    target: markion
                    onReadingSchemeChanged: schemeBox.sync()
                }
                menu: ContextMenu {
                    Repeater {
                        model: Schemes.list
                        MenuItem {
                            text: page.schemeName(modelData.id)
                            onClicked: markion.readingScheme = modelData.id
                        }
                    }
                }
            }

            TextSwitch {
                objectName: "grainSwitch"
                text: qsTr("Grain texture")
                description: qsTr("A fine matte grain over the background of all pages and the cover.")
                checked: markion.grain
                automaticCheck: false
                onClicked: markion.grain = !markion.grain
            }
        }
        VerticalScrollDecorator { }
    }
}
