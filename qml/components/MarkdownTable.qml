import QtQuick 2.6
import Sailfish.Silica 1.0

// A Markdown table as one grid: each column as wide as its content
// needs within limits, spare width shared out, every cell of a row as tall as the row; a table wider than the page
// scrolls sideways. Widths come from text lengths, so no layout passes are needed.
SilicaFlickable {
    id: table

    property var rows: []
    property real fontSize: Theme.fontSizeSmall
    property color textColor: Theme.primaryColor
    property color headerColor: Theme.highlightColor
    property color lineColor: Theme.rgba(Theme.secondaryColor, 0.6)
    property color headerBackground: Theme.rgba(Theme.highlightBackgroundColor, 0.15)
    signal linkActivated(string link)

    readonly property int columns: {
        var n = 0
        for (var i = 0; i < (rows || []).length; i++)
            n = Math.max(n, (rows[i] || []).length)
        return n
    }
    readonly property real pad: Theme.paddingSmall
    readonly property real charWidth: metrics.averageCharacterWidth > 0 ? metrics.averageCharacterWidth : fontSize * 0.55
    readonly property real minColumn: Math.ceil(charWidth * 4 + 2 * pad)
    readonly property real maxColumn: Math.max(Math.ceil(charWidth * 18 + 2 * pad), Math.floor(width * 0.6))
    readonly property var columnWidths: layoutColumns(rows, columns, width, charWidth)
    readonly property real gridWidth: {
        var w = 0
        for (var i = 0; i < columnWidths.length; i++)
            w += columnWidths[i]
        return Math.ceil(w)
    }

    function layoutColumns(rows, columns, available, cw) {
        var widths = [], total = 0, i, r
        for (var c = 0; c < columns; c++) {
            var longest = 0, word = 0
            for (r = 0; r < (rows || []).length; r++) {
                var cell = (rows[r] || [])[c]
                var text = cell ? String(cell.plain || "") : ""
                longest = Math.max(longest, text.length)
                var words = text.split(/\s+/)
                for (i = 0; i < words.length; i++)
                    word = Math.max(word, words[i].length)
            }
            // A long cell wraps; a column never squeezes its longest word below the maximum width.
            var want = Math.max(minColumn, Math.min(maxColumn, Math.max(Math.min(longest, 24), word) * cw * 1.05 + 2 * pad))
            widths.push(want)
            total += want
        }
        if (columns > 0 && total < available) {
            var scale = available / total
            for (i = 0; i < widths.length; i++)
                widths[i] = Math.floor(widths[i] * scale)
        }
        return widths
    }

    FontMetrics { id: metrics; font.pixelSize: table.fontSize }

    height: grid.height + 1
    contentWidth: grid.width + 1
    contentHeight: grid.height + 1
    flickableDirection: Flickable.HorizontalFlick
    interactive: contentWidth > width + 1
    clip: interactive

    Column {
        id: grid
        x: 1; y: 1
        width: table.gridWidth
        Repeater {
            model: table.rows
            delegate: Item {
                id: rowItem
                property var cells: modelData
                readonly property bool header: !!cells && cells.length > 0 && cells[0] && cells[0].header === true
                width: grid.width
                height: {
                    var h = 0
                    for (var i = 0; i < cellRepeater.count; i++) {
                        var it = cellRepeater.itemAt(i)
                        if (it)
                            h = Math.max(h, it.textHeight)
                    }
                    return Math.ceil(h + 2 * table.pad)
                }
                Rectangle {
                    anchors.fill: parent
                    visible: rowItem.header
                    color: table.headerBackground
                }
                Row {
                    Repeater {
                        id: cellRepeater
                        model: table.columns
                        delegate: Item {
                            property var cell: (rowItem.cells || [])[index] || ({})
                            readonly property real textHeight: label.implicitHeight
                            width: table.columnWidths[index] || table.minColumn
                            height: rowItem.height
                            Label {
                                id: label
                                x: table.pad; y: table.pad
                                width: parent.width - 2 * table.pad
                                text: cell.html || ""
                                textFormat: Text.RichText
                                wrapMode: Text.Wrap
                                font.pixelSize: table.fontSize
                                font.bold: cell.header === true
                                color: cell.header === true ? table.headerColor : table.textColor
                                horizontalAlignment: cell.align === "right" ? Text.AlignRight
                                                   : cell.align === "center" ? Text.AlignHCenter : Text.AlignLeft
                                onLinkActivated: table.linkActivated(link)
                            }
                            Rectangle {
                                anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
                                width: 1
                                color: table.lineColor
                            }
                            Rectangle {
                                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                                height: 1
                                color: table.lineColor
                            }
                        }
                    }
                }
            }
        }
    }
    Rectangle { x: 0; y: 0; width: grid.width + 1; height: 1; color: table.lineColor }
    Rectangle { x: 0; y: 0; width: 1; height: grid.height + 1; color: table.lineColor }
    HorizontalScrollDecorator { }
}
