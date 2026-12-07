// 收发记录视图：圆角 6 的 BasicBorder 边框、透明底（与窗口背景一致）与
// 底部 Hemline，默认界面字体按点数显示。正文由 C++ 自绘的 TrafficTextView 按行滚动、只排版和绘制可见行，
// [RX]/[TX] 圆角徽标也由它绘制。支持选中统计、Ctrl 滚轮缩放与按报文定位。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import App

Item {
    id: trafficView

    // 是否暂停自动滚动。
    readonly property bool paused: Traffic.pauseScroll
    // 是否处于搜索保持状态。
    readonly property bool searchActive: Traffic.searchQuery !== ""
    // 是否应自动跟随到底部：未暂停且未在搜索时。
    readonly property bool followBottom: !paused && !searchActive

    // 按下记录区域信号（不拦截按下事件，选择与滚动照常）。
    signal areaPressed()

    // 边框：控件内缩 1 像素，圆角 6。
    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        radius: 6
        color: "transparent"
        border.width: 1
        border.color: Theme.basicBorder
    }

    // 底部 Hemline，获得焦点时换为 2.5 像素主题色标记。
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        anchors.bottomMargin: 1
        height: textView.activeFocus ? 2.5 : 1
        color: textView.activeFocus ? Theme.primaryNormal : Theme.basicHemline
    }

    /*****************************************************
    函数名称：scrollToBottom()
    入口参数：无
    出口参数：无
    函数功能：把记录显示区滚动到最底部
    *****************************************************/
    function scrollToBottom() {
        textView.scrollToBottom()
    }

    /*****************************************************
    函数名称：locate(blockId)
    入口参数：blockId为报文块编号
    出口参数：无
    函数功能：把记录显示区滚动到指定报文并选中其起点
    *****************************************************/
    function locate(blockId) {
        const position = Traffic.blockPosition(blockId)
        if (position < 0)
            return
        textView.locate(position)
        textView.forceActiveFocus()
    }

    // 主题切换时让记录正文与 HEX 配色跟随（控制器会重绘已有记录）。
    Binding {
        target: Traffic
        property: "dark"
        value: Theme.dark
    }

    Binding {
        target: Traffic
        property: "textColor"
        value: Theme.basicText
    }

    // 串口数据追加或重绘后按滚动状态跟随底部。
    Connections {
        target: Traffic
        function onAppended() {
            if (trafficView.followBottom)
                trafficView.scrollToBottom()
        }
        function onRerendered() {
            if (trafficView.followBottom)
                trafficView.scrollToBottom()
        }
        function onPauseScrollChanged() {
            if (!Traffic.pauseScroll)
                trafficView.scrollToBottom()
        }
    }

    TrafficTextView {
        id: textView
        anchors.fill: parent
        anchors.margins: 2
        anchors.leftMargin: 1
        clip: true
        document: Traffic.document
        font.family: Theme.fontFamily
        font.pointSize: Traffic.fontSize
        color: Theme.basicText
        selectionColor: Theme.accent
        selectedTextColor: Theme.accentText
        padding: 4

        // Ctrl 加滚轮调整接收窗口字号。
        onZoomRequested: function(steps) {
            Traffic.fontSize = Traffic.fontSize + steps
        }
        // 选中范围变化时刷新底部字数统计。
        onSelectionChanged: Traffic.updateSelection(textView.selectionStart, textView.selectionEnd)
        // 上次的顶部行号，用于区分滚动与单纯的行数变化。
        property int lastFirstLine: 0
        // 滚动位置变化时让滚动条短暂显示。
        onScrollChanged: {
            if (textView.firstLine !== textView.lastFirstLine) {
                textView.lastFirstLine = textView.firstLine
                scrollActivity.restart()
            }
        }

        Timer {
            id: scrollActivity
            interval: 1000
        }

        // 按行滚动的细滚动条：拖动时把位置换算为顶部行号。
        ThinScrollBar {
            id: scrollBar
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            orientation: Qt.Vertical
            size: textView.lineCount > 0 ? Math.min(1.0, textView.visibleLineCount / textView.lineCount) : 1.0
            position: textView.lineCount > 0 ? textView.firstLine / textView.lineCount : 0.0
            // 与 Flickable 附加滚动条一致：滚动时显示，停止 1 秒后淡出。
            active: scrollBar.hovered || scrollBar.pressed || scrollActivity.running
            onPositionChanged: {
                if (scrollBar.pressed)
                    textView.firstLine = Math.round(scrollBar.position * textView.lineCount)
            }
        }
    }

    // 空状态占位文字：与 QPlainTextEdit 占位一致，左上角起排。
    Text {
        x: textView.x + textView.padding
        y: textView.y + textView.padding
        width: textView.width - 2 * textView.padding
        visible: Traffic.empty
        text: qsTr("连接设备后，收发数据将在这里显示\n使用Ctrl+滚轮缩放调节字体大小")
        wrapMode: Text.WordWrap
        font.family: Theme.fontFamily
        font.pointSize: Traffic.fontSize
        color: Theme.faint
    }

    // 只侦测按下并发出 areaPressed，事件不接受，继续交给下方文本与滚动条处理。
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onPressed: function(mouse) {
            trafficView.areaPressed()
            mouse.accepted = false
        }
    }
}
