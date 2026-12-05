// 报文搜索面板：输入关键字搜索接收报文，结果列表点击后定位到对应报文。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import App

Item {
    id: searchPanel

    // 结果行高。
    readonly property int rowHeight: 40

    // 定位请求，参数为报文块编号。
    signal locateRequested(int blockId)

    Column {
        anchors.fill: parent
        spacing: 7

        // 搜索关键字输入框。
        InputBox {
            id: searchInput
            width: parent.width
            height: Theme.controlHeight
            font.pixelSize: Theme.fontCompact
            clearButtonEnabled: true
            placeholderText: qsTr("搜索接收报文")
            text: Traffic.searchQuery

            // 输入内容变化时同步到控制器并触发防抖搜索。
            onTextChanged: Traffic.searchQuery = text

            // 回车定位到第一条结果。
            onAccepted: {
                if (Traffic.searchResults.length > 0)
                    searchPanel.locateRequested(Traffic.searchResults[0].blockId)
            }

            // 控制器关键字变化（如外部清空）时回填输入框。
            Connections {
                target: Traffic
                function onSearchQueryChanged() {
                    if (searchInput.text !== Traffic.searchQuery)
                        searchInput.text = Traffic.searchQuery
                }
            }

            HoverTip {
                target: searchInput
                text: qsTr("输入关键字搜索，点击下方结果定位到对应报文")
            }
        }

        // 搜索结果列表。
        ListView {
            id: resultList
            width: parent.width
            height: Math.max(0, parent.height - searchInput.height - 7)
            clip: true
            model: Traffic.searchResults
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ThinScrollBar {}

            delegate: Rectangle {
                id: resultRow
                required property int index
                required property var modelData

                width: resultList.width
                height: searchPanel.rowHeight
                radius: Theme.radiusRow
                color: rowMouse.containsMouse ? Theme.hover : "transparent"

                Text {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    text: resultRow.modelData.text
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: Theme.text
                }

                MouseArea {
                    id: rowMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: searchPanel.locateRequested(resultRow.modelData.blockId)
                }

                HoverTip {
                    target: rowMouse
                    text: resultRow.modelData.text
                }
            }
        }
    }

    // 空结果提示，显示在结果区上方居中。
    Text {
        anchors.horizontalCenter: parent.horizontalCenter
        y: searchInput.height + 24
        visible: Traffic.searchQuery !== "" && Traffic.searchResults.length === 0
        text: qsTr("没有匹配的报文")
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        color: Theme.faint
    }
}
