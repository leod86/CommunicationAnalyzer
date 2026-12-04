// RTCM3 解析页：顶部状态与统计卡片，左侧消息概览/帧流水表格，右侧帧字段详情。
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
        anchors.rightMargin: 12
        anchors.topMargin: 8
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
            spacing: 8

            Repeater {
                model: Rtcm.summary

                delegate: Rectangle {
                    id: summaryCard
                    required property var modelData

                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 64
                    radius: Theme.radiusCard
                    color: Theme.cardFill
                    border.width: 1
                    border.color: Theme.cardBorder

                    Column {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 2

                        Text {
                            width: parent.width
                            text: summaryCard.modelData.title
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: Theme.subtext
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

            // 左侧：消息概览 / 帧流水。
            Rectangle {
                SplitView.fillWidth: true
                SplitView.minimumWidth: 320
                radius: Theme.radiusCard
                color: Theme.cardFill
                border.width: 1
                border.color: Theme.cardBorder

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 6

                    Segmented {
                        id: leftSegmented
                        items: [qsTr("消息概览"), qsTr("帧流水")]
                        fontSize: Theme.fontCaption
                        currentIndex: leftStack.currentIndex
                        onActivated: function(index) {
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
                radius: Theme.radiusCard
                color: Theme.cardFill
                border.width: 1
                border.color: Theme.cardBorder

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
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
                        color: Theme.subtext
                    }

                    ListView {
                        id: detailList
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        focus: true
                        boundsBehavior: Flickable.StopAtBounds
                        model: Rtcm.details
                        ScrollBar.vertical: ThinScrollBar {}

                        // 字段列宽：取较小值，保证值列有足够空间。
                        readonly property real fieldWidth: Math.min(160, width * 0.42)
                        property int currentRow: -1

                        delegate: Rectangle {
                            id: detailRow
                            required property int index
                            required property bool isGroup
                            required property string field
                            required property string value

                            width: detailList.width
                            height: 24
                            radius: detailRow.isGroup ? Theme.radiusSmallControl : 0
                            color: {
                                if (detailRow.isGroup)
                                    return Theme.selection
                                if (detailList.currentRow === detailRow.index)
                                    return Theme.hover
                                return "transparent"
                            }

                            Text {
                                id: fieldText
                                x: detailRow.isGroup ? 6 : 14
                                width: detailRow.isGroup ? detailRow.width - 12 : detailList.fieldWidth - 14
                                anchors.verticalCenter: parent.verticalCenter
                                text: detailRow.field
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontCaption
                                font.weight: detailRow.isGroup ? Font.DemiBold : Font.Normal
                                color: detailRow.isGroup ? Theme.text : Theme.subtext
                            }

                            Text {
                                visible: !detailRow.isGroup
                                x: detailList.fieldWidth + 4
                                width: detailRow.width - x - 6
                                anchors.verticalCenter: parent.verticalCenter
                                text: detailRow.value
                                elide: Text.ElideRight
                                font.family: "Consolas"
                                font.pixelSize: Theme.fontCaption
                                color: Theme.text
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
