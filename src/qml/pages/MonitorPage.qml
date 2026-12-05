// 串口监视页：页面边距 12，自上而下为显示工具栏、收发记录与功能面板、状态栏。
// 功能切换条固定在最下方（Pivot 切换单条发送/多字符串发送/报文搜索/协议解析，右侧折叠与位置按钮）；功能面板在底部或右侧，
// 右侧时只显示当前功能标题以减小宽度；面板与收发记录之间可拖动调整大小，也可折叠；位置、大小与折叠状态均保存。
pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Templates as T
import App

Item {
    id: monitorPage

    // 设置项：底部面板当前页与高度。
    Settings {
        id: layoutSettings
        // 供压力测试注入器查找。
        objectName: "monitorLayout"
        category: "layout"
        // 底部面板页码：0 单条发送，1 多字符串发送，2 报文搜索，3 协议解析。
        property int sidePanelPage: 0
        // 底部面板高度。
        property int bottomPanelHeight: 240
        // 功能面板是否放在右侧（否则在底部）。
        property bool sidePanelRight: false
        // 功能面板放在右侧时的宽度。
        property int sidePanelWidth: 400
        // 功能面板是否折叠（折叠后只在底部保留分页标签条）。
        property bool sidePanelCollapsed: false
    }

    // 状态栏文字：12 像素单行，空间不足时省略。
    component StatusText: Text {
        font.family: Theme.fontFamily
        font.pixelSize: 12
        color: Theme.faint
        elide: Text.ElideRight
        maximumLineCount: 1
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

    /*****************************************************
    函数名称：commitFrameTimeout()
    入口参数：无
    出口参数：无
    函数功能：提交断帧时间输入，非法输入回填当前生效值
    *****************************************************/
    function commitFrameTimeout() {
        const value = parseInt(frameTimeoutInput.text)
        if (!isNaN(value))
            Connection.frameTimeout = value
        frameTimeoutInput.text = Connection.frameTimeout
    }

    // 外部修改断帧时间时同步到输入框。
    Connections {
        target: Connection
        function onFrameTimeoutChanged() {
            if (!frameTimeoutInput.activeFocus)
                frameTimeoutInput.text = Connection.frameTimeout
        }
    }

    Component.onCompleted: frameTimeoutInput.text = Connection.frameTimeout

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.topMargin: 8
        anchors.bottomMargin: 6
        spacing: 8

        // 显示工具栏：按宽度自动换行，控件与行间距均为 5。
        Flow {
            id: displayToolbar
            Layout.fillWidth: true
            spacing: 5

            // 数据格式选择。
            ChoiceBox {
                id: displayModeBox
                width: 144
                height: Theme.controlHeight
                font.pixelSize: Theme.fontCompact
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

            // 竖直分隔线（QFrame VLine，高 22）。
            Item {
                width: 3
                height: Theme.controlHeight

                Rectangle {
                    anchors.centerIn: parent
                    width: 1
                    height: 22
                    color: Theme.basicBorderDeep
                }
            }

            // 断帧时间标签。
            Text {
                height: Theme.controlHeight
                verticalAlignment: Text.AlignVCenter
                text: qsTr("断帧(ms)")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCompact
                color: Theme.basicText
            }

            // 断帧时间输入，单位毫秒。
            InputBox {
                id: frameTimeoutInput
                width: 58
                height: Theme.controlHeight
                horizontalAlignment: TextInput.AlignHCenter
                leftPadding: 4
                rightPadding: 4
                font.pixelSize: Theme.fontCompact
                validator: IntValidator { bottom: 1; top: 5000 }
                // 纯数字输入，Windows 下同时关闭输入法候选窗。
                inputMethodHints: Qt.ImhDigitsOnly
                onEditingFinished: monitorPage.commitFrameTimeout()

                HoverTip {
                    target: frameTimeoutInput
                    text: qsTr("连续接收数据静默指定时间后合并为一帧")
                }
            }

            // 清除窗口按钮。
            ToolToggle {
                glyph: Icons.trash
                text: qsTr("清除窗口")
                tip: qsTr("清空显示和统计")
                onClicked: Traffic.clear()
            }
        }

        // 收发记录与功能面板。最下方固定为功能切换条（分页标签 + 折叠与位置按钮），其上为工作区：
        // 面板在底部时收发记录与面板上下分栏，在右侧时左右分栏且面板顶部只显示当前功能标题；折叠时只保留切换条。
        // 收发记录始终占满面板以外的全部空间；面板尺寸取保存值，限制在 [面板最小尺寸, 工作区尺寸 - 手柄 - 收发记录最小尺寸] 内，
        // 空间不足时优先保证面板控件不重叠。
        Item {
            id: dockArea

            // 功能面板是否折叠。
            readonly property bool collapsed: layoutSettings.sidePanelCollapsed
            // 功能面板是否在右侧（折叠时无面板）。
            readonly property bool panelRight: layoutSettings.sidePanelRight && !collapsed
            // 分栏手柄粗细。
            readonly property int handleSize: 10
            // 工作区与切换条的间距。
            readonly property int barGap: 8
            // 收发记录最小宽度（面板在右侧）与最小高度（面板在底部）。
            readonly property int trafficMinWidth: 240
            readonly property int trafficMinHeight: 120
            // 面板最小宽度：右侧面板只放内容与标题，不再受分页标签宽度限制。
            readonly property int panelMinWidth: 320
            // 面板最小高度：至少容纳单条发送面板（窄时第二行换行会变高），避免控件被压缩重叠。
            readonly property int panelMinHeight: Math.max(100, 10 + 10 + Math.ceil(singleSendPanel.implicitHeight))
            // 工作区尺寸（切换条以上）。
            readonly property real workWidth: width
            readonly property real workHeight: Math.max(0, height - switchBar.height - barGap)
            // 拖动中的面板尺寸，未拖动时为 -1。
            property real dragSize: -1
            // 期望的面板尺寸：拖动中取拖动值，否则取保存值。
            readonly property real requestedSize: dragSize >= 0 ? dragSize
                                                                : (panelRight ? layoutSettings.sidePanelWidth : layoutSettings.bottomPanelHeight)
            // 实际面板尺寸（右侧为宽度，底部为高度），折叠时为 0。
            readonly property int panelSize: collapsed ? 0 : Math.round(panelRight
                ? Math.max(panelMinWidth, Math.min(requestedSize, workWidth - handleSize - trafficMinWidth))
                : Math.max(panelMinHeight, Math.min(requestedSize, workHeight - handleSize - trafficMinHeight)))
            // 收发记录与面板之间占用的手柄尺寸，折叠时为 0。
            readonly property int usedHandle: collapsed ? 0 : handleSize

            /*****************************************************
            函数名称：savePanelSize()
            入口参数：无
            出口参数：无
            函数功能：拖动结束后保存当前方向的面板尺寸并结束拖动
            *****************************************************/
            function savePanelSize() {
                if (dragSize < 0)
                    return
                if (panelRight)
                    layoutSettings.sidePanelWidth = panelSize
                else
                    layoutSettings.bottomPanelHeight = panelSize
                dragSize = -1
            }

            /*****************************************************
            函数名称：selectPage(index)
            入口参数：index为功能页下标
            出口参数：无
            函数功能：切换功能页；折叠时展开面板，再次点击当前页时折叠面板
            *****************************************************/
            function selectPage(index) {
                if (!collapsed && sideStack.currentIndex === index) {
                    layoutSettings.sidePanelCollapsed = true
                    return
                }
                sideStack.currentIndex = index
                layoutSettings.sidePanelCollapsed = false
            }

            Layout.fillWidth: true
            Layout.fillHeight: true

            // 当前页变化时保存。
            Connections {
                target: sideStack
                function onCurrentIndexChanged() {
                    layoutSettings.sidePanelPage = sideStack.currentIndex
                }
            }

            // 收发记录显示：占满工作区中面板与手柄以外的空间。
            TrafficView {
                id: trafficView
                x: 0
                y: 0
                width: dockArea.panelRight ? Math.max(0, dockArea.workWidth - dockArea.panelSize - dockArea.usedHandle)
                                           : dockArea.workWidth
                height: dockArea.panelRight ? dockArea.workHeight
                                            : Math.max(0, dockArea.workHeight - dockArea.panelSize - dockArea.usedHandle)
                // 设置开启时，点击记录区域折叠功能面板。
                onAreaPressed: {
                    if (UiSettings.collapsePanelOnLogClick)
                        layoutSettings.sidePanelCollapsed = true
                }
            }

            // 分栏手柄：拖动调整面板尺寸，松开后保存。
            SplitGrip {
                id: dockHandle
                visible: !dockArea.collapsed
                vertical: !dockArea.panelRight
                x: dockArea.panelRight ? trafficView.width : 0
                y: dockArea.panelRight ? 0 : trafficView.height
                width: dockArea.panelRight ? dockArea.handleSize : dockArea.workWidth
                height: dockArea.panelRight ? dockArea.workHeight : dockArea.handleSize
                active: handleMouse.containsMouse || handleMouse.pressed

                MouseArea {
                    id: handleMouse

                    // 按下时的面板尺寸与鼠标位置（区域坐标）。
                    property real startSize: 0
                    property real startPos: 0

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: dockArea.panelRight ? Qt.SplitHCursor : Qt.SplitVCursor

                    onPressed: function(mouse) {
                        const point = mapToItem(dockArea, mouse.x, mouse.y)
                        startPos = dockArea.panelRight ? point.x : point.y
                        startSize = dockArea.panelSize
                        dockArea.dragSize = startSize
                    }
                    onPositionChanged: function(mouse) {
                        if (!pressed)
                            return
                        const point = mapToItem(dockArea, mouse.x, mouse.y)
                        // 手柄向左（上）移动时面板变大。
                        dockArea.dragSize = startSize - ((dockArea.panelRight ? point.x : point.y) - startPos)
                    }
                    onReleased: dockArea.savePanelSize()
                    onCanceled: dockArea.savePanelSize()
                }
            }

            // 功能面板：圆角细边框，透明底；右侧时顶部显示当前功能标题。
            Rectangle {
                id: bottomPanel
                visible: !dockArea.collapsed
                x: dockArea.panelRight ? dockArea.workWidth - width : 0
                y: dockArea.panelRight ? 0 : dockArea.workHeight - height
                width: dockArea.panelRight ? dockArea.panelSize : dockArea.workWidth
                height: dockArea.panelRight ? dockArea.workHeight : dockArea.panelSize
                radius: 6
                color: "transparent"
                border.width: 1
                border.color: Theme.basicBorder
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    anchors.topMargin: dockArea.panelRight ? 4 : 10
                    anchors.bottomMargin: 10
                    spacing: 6

                    // 当前功能标题（仅右侧）。
                    Text {
                        visible: dockArea.panelRight
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        verticalAlignment: Text.AlignVCenter
                        text: monitorPage.sidePages[sideStack.currentIndex]
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        font.bold: true
                        color: Theme.text
                        elide: Text.ElideRight
                    }

                    StackLayout {
                        id: sideStack
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: layoutSettings.sidePanelPage

                        // 单条发送。
                        SingleSendPanel {
                            id: singleSendPanel
                        }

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

            // 功能切换条：固定在最下方，左侧分页标签（再次点击当前页折叠），右侧折叠与位置切换按钮。
            Rectangle {
                id: switchBar
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 4 + 36 + 4
                radius: 6
                color: "transparent"
                border.width: 1
                border.color: Theme.basicBorder

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 6
                    spacing: 4

                    Pivot {
                        id: panelPivot
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        model: monitorPage.sidePages
                        currentIndex: sideStack.currentIndex
                        onPivotClicked: function(index) { dockArea.selectPage(index) }
                    }

                    // 折叠/展开面板：展开时箭头向下，折叠时向上。
                    IconButton {
                        id: collapseButton
                        Layout.preferredWidth: 32
                        Layout.preferredHeight: 32
                        radius: Theme.controlRadius
                        glyph: Icons.chevronDown
                        glyphSize: 13
                        glyphColor: Theme.text
                        rotation: dockArea.collapsed ? 180 : 0
                        onClicked: layoutSettings.sidePanelCollapsed = !layoutSettings.sidePanelCollapsed

                        HoverTip {
                            target: collapseButton
                            text: dockArea.collapsed ? qsTr("展开功能面板") : qsTr("折叠功能面板")
                        }
                    }

                    // 切换面板位置：图标画出点击后面板所在的位置（右侧竖条或底部横条）。
                    T.AbstractButton {
                        id: dockButton
                        readonly property bool targetBottom: layoutSettings.sidePanelRight
                        Layout.preferredWidth: 32
                        Layout.preferredHeight: 32
                        hoverEnabled: true
                        onClicked: {
                            layoutSettings.sidePanelRight = !layoutSettings.sidePanelRight
                            layoutSettings.sidePanelCollapsed = false
                        }

                        background: Rectangle {
                            radius: Theme.controlRadius
                            color: dockButton.pressed ? Theme.pressFill : (dockButton.hovered ? Theme.hoverFill : "transparent")
                        }

                        contentItem: Item {
                            Rectangle {
                                anchors.centerIn: parent
                                width: 16
                                height: 14
                                radius: 2
                                color: "transparent"
                                border.width: 1.5
                                border.color: Theme.text

                                // 目标位置的填充条。
                                Rectangle {
                                    x: dockButton.targetBottom ? 0 : parent.width - width
                                    y: dockButton.targetBottom ? parent.height - height : 0
                                    width: dockButton.targetBottom ? parent.width : 6
                                    height: dockButton.targetBottom ? 5 : parent.height
                                    radius: 2
                                    color: Theme.text
                                }
                            }
                        }

                        HoverTip {
                            target: dockButton
                            text: dockButton.targetBottom ? qsTr("把功能面板移到底部") : qsTr("把功能面板移到右侧")
                        }
                    }
                }
            }
        }

        // 底部状态栏：左侧连接状态，中间选中字数，右侧收发速率，单行显示。
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 4
            Layout.rightMargin: 4
            spacing: 16

            StatusText {
                text: Connection.statusText
                Layout.fillWidth: true
                Layout.preferredWidth: 1
            }

            StatusText {
                text: Traffic.selectionText
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
                Layout.preferredWidth: 1
            }

            StatusText {
                text: Traffic.transferText
                horizontalAlignment: Text.AlignRight
                Layout.fillWidth: true
                Layout.preferredWidth: 1
            }
        }
    }
}
