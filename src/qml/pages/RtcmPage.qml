// RTCM3 解析页：仿旧版 RtcmPage。ElaScrollPage 默认左上边距 20 加布局边距 8、间距 8；顶部状态与清空按钮、五张统计卡片（ElaScrollPageArea 样式），
// 左侧 Pivot 切换消息概览/帧流水表格，右侧带边框的帧字段详情，分栏手柄宽 8。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App

Item {
    id: rtcmPage

    // 帧流水列定义。
    readonly property var frameColumns: [
        { title: qsTr("序号"), role: "sequence", width: 56 },
        { title: qsTr("时间"), role: "time", width: 88 },
        { title: qsTr("消息"), role: "message", width: 70 },
        { title: qsTr("名称"), role: "name", width: 128 },
        { title: qsTr("长度"), role: "length", width: 50 },
        { title: qsTr("CRC"), role: "crcOk", width: 50,
          format: function(value) { return value ? "OK" : qsTr("错误") },
          dangerWhen: function(value) { return !value } },
        { title: qsTr("Sync"), role: "sync", width: 46 },
        { title: qsTr("摘要"), role: "summary", width: -1 }
    ]

    // 消息概览列定义。
    readonly property var messageColumns: [
        { title: qsTr("消息号"), role: "message", width: 70 },
        { title: qsTr("名称"), role: "name", width: 128 },
        { title: qsTr("次数"), role: "count", width: 64 },
        { title: qsTr("占比"), role: "ratio", width: 70 },
        { title: qsTr("频率(Hz)"), role: "frequency", width: 86 },
        { title: qsTr("最后到达"), role: "lastTime", width: 160 },
        { title: qsTr("CRC错误"), role: "crcErrors", width: 70,
          dangerWhen: function(value) { return Number(value) > 0 } },
        { title: qsTr("Sync"), role: "sync", width: 46 },
        { title: qsTr("最新摘要"), role: "summary", width: -1 }
    ]

    // 帧流水跟随到最后一行并刷新详情。
    function followFrames() {
        if (frameTable.count <= 0)
            return
        frameTable.followLastRow()
        Rtcm.selectFrame(frameTable.currentRow)
    }

    // 新帧到达：自动跟随且当前为帧流水页时定位到最新帧。
    Connections {
        target: Rtcm
        function onFramesAppended() {
            if (Rtcm.autoFollow && leftStack.currentIndex === 1)
                rtcmPage.followFrames()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.topMargin: 8
        anchors.rightMargin: 12
        anchors.bottomMargin: 8
        spacing: 8

        // 顶部：连接状态与清空按钮。
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                Layout.fillWidth: true
                text: Rtcm.statusText
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: 13
                color: Theme.text
            }

            ToolToggle {
                glyph: Icons.trash
                text: qsTr("清空")
                font.pixelSize: Theme.fontBody
                tip: qsTr("清空已解析的帧与统计信息")
                onClicked: {
                    Rtcm.clear()
                    frameTable.currentRow = -1
                    messageTable.currentRow = -1
                }
            }
        }

        // 统计卡片：累计帧数、平均帧率、CRC 错误、噪声字节、消息类型。
        RowLayout {
            Layout.fillWidth: true
            // 旧版卡片比此处低约 1 像素、矮 1 像素（截图实测）。
            Layout.topMargin: 1
            spacing: 8

            Repeater {
                model: Rtcm.summary

                delegate: Rectangle {
                    id: summaryCard
                    required property var modelData

                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 63
                    radius: 6
                    color: Theme.basicBaseAlpha
                    border.width: 1
                    border.color: Theme.basicBorder

                    Column {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        // 与旧版文字位置对齐：标题距卡片顶约 18、数值与标题间距 4。
                        anchors.verticalCenterOffset: 1.5
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 4

                        Text {
                            width: parent.width
                            text: summaryCard.modelData.title
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: Theme.basicText
                        }

                        Text {
                            width: parent.width
                            text: summaryCard.modelData.value
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: 20
                            font.weight: Font.DemiBold
                            color: Theme.text
                        }
                    }
                }
            }
        }

        // 主体：左侧表格与右侧详情。
        SplitView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            orientation: Qt.Horizontal

            handle: SplitGrip {}

            // 左侧：消息概览 / 帧流水（无边框，Pivot 与表格间距 4）。
            Item {
                SplitView.fillWidth: true
                SplitView.minimumWidth: 440

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 4

                    Pivot {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        model: [qsTr("消息概览"), qsTr("帧流水")]
                        currentIndex: leftStack.currentIndex
                        onPivotClicked: function(index) {
                            leftStack.currentIndex = index
                            if (index === 1 && Rtcm.autoFollow)
                                rtcmPage.followFrames()
                            else if (index === 1 && frameTable.currentRow >= 0)
                                Rtcm.selectFrame(frameTable.currentRow)
                            else if (index === 0 && messageTable.currentRow >= 0)
                                Rtcm.selectMessage(messageTable.currentRow)
                        }
                    }

                    StackLayout {
                        id: leftStack
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: 0

                        DataTable {
                            id: messageTable
                            model: Rtcm.messages
                            columns: rtcmPage.messageColumns
                            onRowClicked: function(row) { Rtcm.selectMessage(row) }
                            onCopyRequested: function(row) {
                                if (row >= 0)
                                    Rtcm.copyRows(1, [row])
                            }
                        }

                        DataTable {
                            id: frameTable
                            model: Rtcm.frames
                            columns: rtcmPage.frameColumns
                            onRowClicked: function(row) {
                                Rtcm.autoFollow = row >= frameTable.count - 1
                                Rtcm.selectFrame(row)
                            }
                            onCopyRequested: function(row) {
                                if (row >= 0)
                                    Rtcm.copyRows(0, [row])
                            }
                        }
                    }
                }
            }

            // 右侧：帧字段详情。
            Rectangle {
                SplitView.minimumWidth: 280
                SplitView.preferredWidth: 360
                // QFrame StyledPanel：1 像素直角边框，透明底。
                color: "transparent"
                border.width: 1
                border.color: Theme.basicBorder

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.topMargin: 7
                    anchors.rightMargin: 8
                    anchors.bottomMargin: 8
                    spacing: 5

                    Text {
                        Layout.fillWidth: true
                        text: Rtcm.detailTitle
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        color: Theme.text
                    }

                    Text {
                        Layout.fillWidth: true
                        text: Rtcm.detailSubtitle
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontCaption
                        color: Theme.basicText
                    }

                    // 帧字段树：仿 ElaTreeView，外框圆角 3，表头“字段/值”，行高 35，子项缩进 20。
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: 1
                            radius: 3
                            color: Theme.basicBaseAlpha
                            border.width: 1
                            border.color: Theme.popupBorder
                        }

                        // 表头。
                        Row {
                            id: detailHeader
                            x: 1
                            y: 1
                            width: parent.width - 2
                            height: 28

                            Repeater {
                                model: [qsTr("字段"), qsTr("值")]

                                delegate: Item {
                                    id: detailHeaderCell
                                    required property int index
                                    required property string modelData
                                    width: index === 0 ? detailList.fieldWidth : detailHeader.width - detailList.fieldWidth
                                    height: detailHeader.height

                                    Rectangle {
                                        width: parent.width - 1
                                        height: parent.height
                                        color: Theme.basicBaseDeepAlpha
                                    }

                                    Text {
                                        anchors.fill: parent
                                        leftPadding: 5
                                        verticalAlignment: Text.AlignVCenter
                                        text: detailHeaderCell.modelData
                                        font.family: Theme.fontFamily
                                        font.pixelSize: Theme.fontBody
                                        color: Theme.basicText
                                    }
                                }
                            }
                        }

                        ListView {
                            id: detailList
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: detailHeader.bottom
                            anchors.bottom: parent.bottom
                            anchors.margins: 1
                            anchors.topMargin: 0
                            clip: true
                            focus: true
                            boundsBehavior: Flickable.StopAtBounds
                            model: Rtcm.details
                            ScrollBar.vertical: ThinScrollBar {}

                            // 字段列宽：同旧版 QHeaderView::ResizeToContents，取各行“缩进 + 文字宽 + 6”与表头文字的最大值；
                            // 文字从缩进后再右移 21 像素绘制，超出列宽的部分被裁掉（与旧版一致）。
                            property real fieldWidth: 40
                            property int currentRow: -1

                            /*****************************************************
                            函数名称：updateFieldWidth()
                            入口参数：无
                            出口参数：无
                            函数功能：按全部字段文字重新计算字段列宽
                            *****************************************************/
                            function updateFieldWidth() {
                                let widest = 40
                                for (let i = 0; i < fieldMeasure.count; ++i) {
                                    const item = fieldMeasure.itemAt(i)
                                    if (item)
                                        widest = Math.max(widest, item.width)
                                }
                                fieldWidth = Math.ceil(widest)
                            }

                            // 隐藏的测量项：逐行给出字段列所需宽度。
                            Repeater {
                                id: fieldMeasure
                                model: Rtcm.details
                                onCountChanged: Qt.callLater(detailList.updateFieldWidth)

                                delegate: Text {
                                    required property bool isGroup
                                    required property string field
                                    // 宽度即该行所需列宽：根节点缩进 20，分组下的子节点缩进 40（只有一行占位时为根节点）。
                                    width: (isGroup || fieldMeasure.count <= 1 ? 20 : 40) + implicitWidth + 6
                                    visible: false
                                    text: field
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
                                    onWidthChanged: Qt.callLater(detailList.updateFieldWidth)
                                }
                            }

                            delegate: Item {
                                id: detailRow
                                required property int index
                                required property bool isGroup
                                required property string field
                                required property string value

                                width: detailList.width
                                height: 35

                                // 行底色：上下各内缩 2，选中 BasicSelectedAlpha，悬停 BasicHoverAlpha。
                                Rectangle {
                                    anchors.fill: parent
                                    anchors.topMargin: 2
                                    anchors.bottomMargin: 2
                                    radius: 3
                                    color: {
                                        if (detailList.currentRow === detailRow.index)
                                            return detailMouse.containsMouse ? Theme.basicSelectedHoverAlpha : Theme.basicSelectedAlpha
                                        return detailMouse.containsMouse ? Theme.basicHoverAlpha : "transparent"
                                    }
                                }

                                // 选中主色竖标记。
                                Rectangle {
                                    visible: detailList.currentRow === detailRow.index
                                    x: 3
                                    y: Math.floor(detailRow.height / 4)
                                    width: 3
                                    height: detailRow.height - 2 * y
                                    radius: 3
                                    color: Theme.primaryNormal
                                }

                                // 字段名：根节点缩进 20，分组下的子节点再缩进 20，文字距缩进 21；
                                // 只有一行（未选择帧占位）时该行为根节点。
                                Text {
                                    id: fieldText
                                    x: (detailRow.isGroup || detailList.count <= 1 ? 20 : 40) + 21
                                    width: Math.max(0, detailList.fieldWidth - x)
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: detailRow.field
                                    clip: true
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
                                    color: Theme.basicText
                                }

                                Text {
                                    visible: !detailRow.isGroup
                                    x: detailList.fieldWidth
                                    width: detailRow.width - x - 6
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: detailRow.value
                                    elide: Text.ElideRight
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontBody
                                    color: Theme.basicText
                                }

                                MouseArea {
                                    id: detailMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    onClicked: {
                                        detailList.currentRow = detailRow.index
                                        detailList.forceActiveFocus()
                                    }
                                }

                                HoverTip {
                                    target: detailMouse
                                    text: detailRow.isGroup ? "" : detailRow.value
                                }
                            }

                            Keys.onPressed: function(event) {
                                if (event.key === Qt.Key_C && (event.modifiers & Qt.ControlModifier)
                                        && detailList.currentRow >= 0) {
                                    Rtcm.copyRows(2, [detailList.currentRow])
                                    event.accepted = true
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
