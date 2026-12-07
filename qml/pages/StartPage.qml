import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"
import Sailfish.Pickers 1.0

Page {
    id: page
    objectName: "startPage"
    allowedOrientations: Orientation.All

    GrainOverlay { }

    // The picker pops itself after a choice; the document is opened once this page is active again.
    property string pickedPath: ""

    onStatusChanged: {
        if (status === PageStatus.Activating) {
            history.refresh()
            window.coverTitle = ""
            window.coverFile = ""
            window.coverProgress = -1
        }
        if (status === PageStatus.Active && pickedPath !== "") {
            var path = pickedPath
            pickedPath = ""
            window.openDocument(path)
        }
    }

    Component {
        id: filePicker
        FilePickerPage {
            title: qsTr("Open Markdown file")
            nameFilters: markion.nameFilters
            // Only home and memory cards: Sailjail lets Markion read Documents, Downloads and memory cards.
            showSystemFiles: false
            onSelectedContentPropertiesChanged: {
                if (selectedContentProperties && selectedContentProperties.filePath)
                    page.pickedPath = selectedContentProperties.filePath
            }
        }
    }

    function openPicker() {
        return pageStack.push(filePicker)
    }

    RemorsePopup { id: clearRemorse }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: history

        header: Column {
            width: list.width
            PageHeader {
                title: "Markion"
                description: qsTr("Markdown reader")
            }
            SectionHeader {
                text: qsTr("Recent documents")
                visible: history.count > 0
            }
        }

        PullDownMenu {
            MenuItem {
                text: qsTr("About")
                onClicked: pageStack.push(Qt.resolvedUrl("AboutPage.qml"))
            }
            MenuItem {
                text: qsTr("Appearance")
                onClicked: pageStack.push(Qt.resolvedUrl("SettingsPage.qml"))
            }
            MenuItem {
                text: qsTr("Clear history")
                visible: history.count > 0
                onClicked: clearRemorse.execute(qsTr("Clearing history"), function() { history.clear() })
            }
            MenuItem {
                text: qsTr("Open file")
                onClicked: page.openPicker()
            }
        }

        delegate: ListItem {
            id: item
            contentHeight: Math.max(Theme.itemSizeMedium, column.height + 2 * Theme.paddingMedium)
            menu: Component {
                ContextMenu {
                    MenuItem {
                        text: qsTr("Remove from history")
                        onClicked: item.remorseDelete(function() { history.remove(index) })
                    }
                    MenuItem {
                        text: qsTr("Copy path")
                        onClicked: {
                            Clipboard.text = model.path
                            Notices.show(qsTr("Copied to clipboard"), Notice.Short)
                        }
                    }
                }
            }
            onClicked: {
                if (!markion.fileExists(model.path)) {
                    history.refresh()
                    Notices.show(qsTr("This file has been moved or deleted. You can remove it from the history."), Notice.Long)
                    return
                }
                window.openDocument(model.path)
            }

            Icon {
                id: icon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/icon-m-file-formatted"
                opacity: model.exists ? 1.0 : Theme.opacityLow
            }
            Column {
                id: column
                anchors {
                    left: icon.right; leftMargin: Theme.paddingMedium
                    right: parent.right; rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    text: model.title !== "" ? model.title : model.name
                    truncationMode: TruncationMode.Fade
                    color: item.highlighted ? Theme.highlightColor : (model.exists ? Theme.primaryColor : Theme.secondaryColor)
                }
                Label {
                    width: parent.width
                    text: model.title !== "" && model.title !== model.name ? model.name : model.folder
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
                Label {
                    width: parent.width
                    visible: model.title !== "" && model.title !== model.name
                    text: model.folder
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
                }
                Label {
                    visible: !model.exists
                    text: qsTr("File not found")
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.errorColor
                }
            }
        }

        ViewPlaceholder {
            enabled: history.count === 0
            text: qsTr("No recent documents")
            hintText: qsTr("Pull down to open a Markdown file, or open one from the file manager.")
        }

        VerticalScrollDecorator { }
    }
}
