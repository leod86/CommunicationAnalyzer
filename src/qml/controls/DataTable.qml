// 通用表格：顶部表头行加 ListView 数据行，按列定义的角色名取值，宽度 -1 的列填满剩余宽度。
pragma ComponentBehavior: Bound

import QtQuick
import App

Item {
    id: table

    // 列定义列表：[{title, role, width, format, dangerWhen}]，width 取 -1 表示填满剩余宽度。
    property var columns: []
    // 数据模型（QAbstractItemModel 或普通列表模型）。
    property alias model: tableView.model
    // 行高。
    property int rowHeight: 26
    // 表头高度。
    property int headerHeight: 28
    // 当前选中行号，-1 表示无选中。
    property int currentRow: -1

    // 复制当前行的请求，参数为行号。
    signal copyRequested(int row)
    // 行被点击，参数为行号。
    signal rowClicked(int row)

    implicitWidth: 320
    implicitHeight: headerHeight + rowHeight * 6
    // 当前行数。
    readonly property int count: tableView.count
    // 固定列宽之和。
    readonly property real fixedWidth: {
        let total = 0
        for (let i = 0; i < columns.length; ++i) {
            if (columns[i].width > 0)
                total += columns[i].width
        }
        return total
    }
    // 填满剩余宽度的列数。
    readonly property int fillCount: {
        let count = 0
        for (let i = 0; i < columns.length; ++i) {
            if (!(columns[i].width > 0))
                ++count
        }
        return count
    }
    // 内容总宽：不小于控件宽度，窄窗口时靠横向滚动查看被压缩的列。
    readonly property real totalWidth: Math.max(width, fixedWidth + fillCount * 60)

    // 单元格文字：列可用 format(value) 定制显示，默认直接转字符串。
    function cellText(row, column) {
        if (!row)
            return ""
        const value = row[column.role]
        if (column.format !== undefined)
            return column.format(value)
        return value === undefined || value === null ? "" : "" + value
    }

    // 单元格文字颜色：列可用 dangerWhen(value) 指定返回 true 时使用 danger 色。
    function cellColor(row, column) {
        if (row && column.dangerWhen !== undefined && column.dangerWhen(row[column.role]))
            return Theme.danger
        return Theme.text
    }

    // 指定列的实际宽度，-1 列平分剩余宽度。
    function columnWidth(column) {
        if (column.width > 0)
            return column.width
        return fillCount > 0 ? Math.max(60, (totalWidth - fixedWidth) / fillCount) : 0
    }

    // 滚动到末尾并选中最后一行。
    function followLastRow() {
        if (tableView.count <= 0)
            return
        currentRow = tableView.count - 1
        tableView.positionViewAtEnd()
    }

    // 表头：随内容横向偏移，与数据行保持对齐。
    Item {
        id: headerArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: table.headerHeight
        clip: true

        Row {
            id: headerRow
            x: -tableView.contentX
            height: headerArea.height

            Repeater {
                model: table.columns

                delegate: Text {
                    required property var modelData
                    width: table.columnWidth(modelData)
                    height: headerRow.height
                    leftPadding: 8
                    rightPadding: 8
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    text: modelData.title
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: Theme.subtext
                }
            }
        }
    }

    // 表头与数据行之间的分隔线。
    Rectangle {
        id: headerSeparator
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: headerArea.bottom
        height: 1
        color: Theme.cardBorder
    }

    // 数据行列表，支持横向滚动与键盘复制。
    ListView {
        id: tableView
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: headerSeparator.bottom
        anchors.bottom: parent.bottom
        clip: true
        focus: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: table.totalWidth
        ScrollBar.vertical: ThinScrollBar { orientation: Qt.Vertical }
        ScrollBar.horizontal: ThinScrollBar { orientation: Qt.Horizontal }

        delegate: Rectangle {
            id: rowItem
            required property int index
            // 本行模型数据，供单元格按角色名取值。
            required property var model
            readonly property var rowData: model

            width: table.totalWidth
            height: table.rowHeight
            color: {
                if (table.currentRow === rowItem.index)
                    return Theme.selection
                if (rowMouse.containsMouse)
                    return Theme.hover
                return rowItem.index % 2 === 1 ? Theme.cardFill : "transparent"
            }

            Row {
                anchors.fill: parent

                Repeater {
                    model: table.columns

                    delegate: Text {
                        required property var modelData
                        width: table.columnWidth(modelData)
                        height: rowItem.height
                        leftPadding: 8
                        rightPadding: 8
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        text: table.cellText(rowItem.rowData, modelData)
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: table.cellColor(rowItem.rowData, modelData)
                    }
                }
            }

            MouseArea {
                id: rowMouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: {
                    table.currentRow = rowItem.index
                    tableView.forceActiveFocus()
                    table.rowClicked(rowItem.index)
                }
            }
        }

        Keys.onPressed: function(event) {
            if (event.key === Qt.Key_C && (event.modifiers & Qt.ControlModifier)) {
                table.copyRequested(table.currentRow)
                event.accepted = true
            }
        }
    }
}
