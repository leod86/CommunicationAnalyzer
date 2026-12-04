// 串口监视页：顶部显示工具栏、中部收发记录与右侧功能面板、底部状态栏。
pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import App

Item {
    id: monitorPage

    // 设置项：右侧面板当前页与分栏宽度。
    Settings {
        id: layoutSettings
        category: "layout"
        // 右侧面板页码：0 单条发送，1 多字符串发送，2 报文搜索，3 协议解析。
        property int sidePanelPage: 0
        // 右侧面板宽度。
        property int sidePanelWidth: 320
    }

    readonly property var displayModes: [
        { text: qsTr("RawData-文本"), value: 0 },
        { text: qsTr("RawData-HEX"), value: 1 },
        { text: qsTr("RawData-HEX对照"), value: 2 }
    ]
    readonly property var sidePages: [qsTr("单条发送"), qsTr("多字符串发送"), qsTr("报文搜索"), qsTr("协议解析")]

    // 选择日志保存目录，取消时保持日志关闭。
    FolderDialog {
        id: logFolderDialog
        title: qsTr("选择日志保存目录")
        currentFolder: Traffic.logDirectory()
        onAccepted: Traffic.startLog(selectedFolder)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 8
        anchors.bottomMargin: 8
        spacing: 8

        // 显示工具栏：数据格式、显示开关与清除按钮，窄时横向滚动。
        Flickable {
            Layout.fillWidth: true
            implicitHeight: Theme.controlHeight
            contentWidth: displayToolbar.implicitWidth
            contentHeight: displayToolbar.implicitHeight
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            clip: true
            ScrollBar.horizontal: ThinScrollBar { orientation: Qt.Horizontal }

            RowLayout {
                id: displayToolbar
                spacing: 6

                // 数据格式选择。
                ChoiceBox {
                    id: displayModeBox
                    Layout.preferredWidth: 144
                    Layout.preferredHeight: 30
                    model: monitorPage.displayModes
                    textRole: "text"
                    valueRole: "value"
                    currentIndex: count > 0 ? indexOfValue(Traffic.displayMode) : -1
                    onActivated: Traffic.displayMode = currentValue

                    HoverTip {
                        target: displayModeBox
                        text: qsTr("选择固定RawData显示方式；自定义解析显示将在后续加入")
                    }
                }

                // 时间显示开关。
                ToolToggle {
                    glyph: Icons.clock
                    text: qsTr("Time")
                    checked: Traffic.showTime
                    onClicked: Traffic.showTime = !Traffic.showTime
                }

                // UTF-8 解码开关。
                ToolToggle {
                    glyph: Icons.fileLines
                    text: qsTr("UTF-8")
                    checked: Traffic.utf8
                    onClicked: Traffic.utf8 = !Traffic.utf8
                }

                // 接收数据显示开关。
                ToolToggle {
                    glyph: Icons.eye
                    text: qsTr("RX")
                    checked: Traffic.showRx
                    onClicked: Traffic.showRx = !Traffic.showRx
                }

                // 发送数据显示开关。
                ToolToggle {
                    glyph: Icons.eye
                    text: qsTr("TX")
                    checked: Traffic.showTx
                    onClicked: Traffic.showTx = !Traffic.showTx
                }

                // 日志记录开关，开启时先选择保存目录。
                ToolToggle {
                    id: logToggle
                    glyph: Icons.circle
                    text: qsTr("Log")
                    tip: qsTr("将后续收发数据写入日志文件")

                    checked: Traffic.logging
                    // 开启日志前先选择保存目录；取消选择时保持关闭。
                    onClicked: Traffic.logging ? Traffic.stopLog() : logFolderDialog.open()
                }

                // 暂停滚动开关，选中时文字改为恢复滚动。
                ToolToggle {
                    glyph: Traffic.pauseScroll ? Icons.play : Icons.pause
                    text: Traffic.pauseScroll ? qsTr("恢复滚动") : qsTr("暂停滚动")
                    checked: Traffic.pauseScroll
                    tip: qsTr("锁定当前滚动位置，收发数据仍继续追加")
                    onClicked: Traffic.pauseScroll = !Traffic.pauseScroll
                }

                // 竖直分隔线。
                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 22
                    color: Theme.cardBorder
                }

                // 清除窗口按钮。
                ToolToggle {
                    glyph: Icons.trash
                    text: qsTr("清除窗口")
                    tip: qsTr("清空显示和统计")
                    onClicked: Traffic.clear()
                }
            }
        }

        // 中部：收发记录与右侧面板。
        SplitView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            orientation: Qt.Horizontal

            // 收发记录显示。
            TrafficView {
                id: trafficView
                SplitView.fillWidth: true
                SplitView.minimumWidth: 240
            }

            // 右侧功能面板。
            Rectangle {
                id: sidePanel
                SplitView.preferredWidth: Math.max(320, layoutSettings.sidePanelWidth)
                SplitView.minimumWidth: 320
                radius: Theme.radiusCard
                color: Theme.cardFill
                border.width: 1
                border.color: Theme.cardBorder

                // 当前页变化时保存。
                Connections {
                    target: sideStack
                    function onCurrentIndexChanged() {
                        layoutSettings.sidePanelPage = sideStack.currentIndex
                    }
                }

                // 拖动分栏结束后保存宽度。
                Connections {
                    target: sidePanel.SplitView.view
                    enabled: sidePanel.SplitView.view !== null
                    function onResizingChanged() {
                        if (!sidePanel.SplitView.view.resizing)
                            layoutSettings.sidePanelWidth = sidePanel.width
                    }
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 7

                    // 面板分页选择。
                    Segmented {
                        id: sideSegmented
                        Layout.fillWidth: true
                        items: monitorPage.sidePages
                        fontSize: Theme.fontCaption
                        currentIndex: sideStack.currentIndex
                        onActivated: function(index) { sideStack.currentIndex = index }
                    }

                    StackLayout {
                        id: sideStack
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: layoutSettings.sidePanelPage

                        // 单条发送。
                        SingleSendPanel {}

                        // 多字符串发送。
                        MultiSendPanel {}

                        // 报文搜索。
                        TrafficSearchPanel {
                            onLocateRequested: function(blockId) { trafficView.locate(blockId) }
                        }

                        // 协议解析。
                        ProtocolPanel {}
                    }
                }
            }
        }

        // 底部状态栏：连接状态、选中字数、收发速率。
        GridLayout {
            Layout.fillWidth: true
            columns: 3
            columnSpacing: 8

            Text {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignLeft
                text: Connection.statusText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: Theme.subtext
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignHCenter
                horizontalAlignment: Text.AlignHCenter
                text: Traffic.selectionText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: Theme.subtext
                elide: Text.ElideRight
            }

            Text {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignRight
                horizontalAlignment: Text.AlignRight
                text: Traffic.transferText
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: Theme.subtext
                elide: Text.ElideRight
            }
        }
    }
}
