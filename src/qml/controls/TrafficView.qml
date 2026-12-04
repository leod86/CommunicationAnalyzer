// 收发记录视图：卡片内只读富文本显示区，支持等宽字体、选中统计、Ctrl 滚轮缩放与按报文定位。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import App

// 卡片底色与描边与 Card 一致，但内容按四边锚定而不是纵向排列，故直接自绘矩形。
Rectangle {
    id: trafficView

    // 是否暂停自动滚动。
    readonly property bool paused: Traffic.pauseScroll
    // 是否处于搜索保持状态。
    readonly property bool searchActive: Traffic.searchQuery !== ""
    // 是否应自动跟随到底部：未暂停且未在搜索时。
    readonly property bool followBottom: !paused && !searchActive

    radius: Theme.radiusCard
    color: Theme.cardFill
    border.width: 1
    border.color: Theme.cardBorder

    /*****************************************************
    函数名称：scrollToBottom()
    入口参数：无
    出口参数：无
    函数功能：把记录显示区滚动到最底部
    *****************************************************/
    function scrollToBottom() {
        contentFlickable.contentY = Math.max(0, contentFlickable.contentHeight - contentFlickable.height)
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
        const rect = textEdit.positionToRectangle(position)
        const target = textEdit.y + rect.y + rect.height / 2 - contentFlickable.height / 2
        contentFlickable.contentY = Math.max(0,
                                            Math.min(contentFlickable.contentHeight - contentFlickable.height,
                                                     target))
        textEdit.cursorPosition = position
        textEdit.forceActiveFocus()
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

    Flickable {
        id: contentFlickable
        anchors.fill: parent
        anchors.margins: 10
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ThinScrollBar {}

        TextEdit {
            id: textEdit
            width: Math.max(contentFlickable.width, implicitWidth)
            readOnly: true
            selectByMouse: true
            selectByKeyboard: true
            textFormat: TextEdit.RichText
            wrapMode: TextEdit.Wrap
            color: Theme.text
            selectionColor: Theme.accent
            selectedTextColor: Theme.accentText
            font.family: "Consolas"
            font.pixelSize: Math.round(Traffic.fontSize * 1.35)
            padding: 0

            Component.onCompleted: Traffic.attachDocument(textEdit.textDocument)

            // 选中范围变化时刷新底部字数统计。
            onSelectedTextChanged: Traffic.updateSelection(textEdit.selectionStart, textEdit.selectionEnd)

            // Ctrl 加滚轮调整接收窗口字号。
            WheelHandler {
                acceptedModifiers: Qt.ControlModifier
                onWheel: function(event) {
                    if (event.angleDelta.y === 0)
                        return
                    Traffic.fontSize = Traffic.fontSize + (event.angleDelta.y > 0 ? 1 : -1)
                }
            }
        }
    }

    // 空状态占位文字。
    Text {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, implicitWidth)
        visible: Traffic.empty
        text: qsTr("连接设备后，收发数据将在这里显示\n使用Ctrl+滚轮缩放调节字体大小")
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        color: Theme.faint
    }
}
