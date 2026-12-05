// 收发记录视图：圆角 6 的 BasicBorder 边框、透明底（与窗口背景一致）与
// 底部 Hemline，默认界面字体按点数显示；[RX]/[TX] 标签上覆盖圆角徽标。支持选中统计、Ctrl 滚轮缩放与按报文定位。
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

    // 当前可见区域内的方向标签（position、length、received）。
    property var visibleTags: []

    /*****************************************************
    函数名称：refreshBadges()
    入口参数：无
    出口参数：无
    函数功能：重新获取可见区域内的方向标签，供徽标层绘制
    *****************************************************/
    function refreshBadges() {
        if (Traffic.empty) {
            visibleTags = []
            return
        }
        const top = contentFlickable.contentY - textEdit.y
        const from = textEdit.positionAt(0, top)
        const to = textEdit.positionAt(textEdit.width, top + contentFlickable.height)
        visibleTags = Traffic.directionTags(from, to)
    }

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
        height: textEdit.activeFocus ? 2.5 : 1
        color: textEdit.activeFocus ? Theme.primaryNormal : Theme.basicHemline
    }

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
            Qt.callLater(trafficView.refreshBadges)
        }
        function onRerendered() {
            if (trafficView.followBottom)
                trafficView.scrollToBottom()
            Qt.callLater(trafficView.refreshBadges)
        }
        function onEmptyChanged() {
            Qt.callLater(trafficView.refreshBadges)
        }
        function onPauseScrollChanged() {
            if (!Traffic.pauseScroll)
                trafficView.scrollToBottom()
        }
    }

    Flickable {
        id: contentFlickable
        anchors.fill: parent
        anchors.margins: 2
        anchors.leftMargin: 1
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: textEdit.height
        ScrollBar.vertical: ThinScrollBar {}
        onContentYChanged: Qt.callLater(trafficView.refreshBadges)
        onHeightChanged: Qt.callLater(trafficView.refreshBadges)

        // Ctrl 加滚轮调整接收窗口字号，整个显示区内有效。
        WheelHandler {
            acceptedModifiers: Qt.ControlModifier
            onWheel: function(event) {
                if (event.angleDelta.y === 0)
                    return
                Traffic.fontSize = Traffic.fontSize + (event.angleDelta.y > 0 ? 1 : -1)
            }
        }

        TextEdit {
            id: textEdit
            width: contentFlickable.width
            // 至少铺满显示区，空白处也能点击获得焦点。
            height: Math.max(implicitHeight, contentFlickable.height)
            readOnly: true
            selectByMouse: true
            selectByKeyboard: true
            textFormat: TextEdit.RichText
            wrapMode: TextEdit.Wrap
            color: Theme.basicText
            selectionColor: Theme.accent
            selectedTextColor: Theme.accentText
            font.family: Theme.fontFamily
            font.pointSize: Traffic.fontSize
            padding: 4
            onWidthChanged: Qt.callLater(trafficView.refreshBadges)
            onFontChanged: Qt.callLater(trafficView.refreshBadges)

            Component.onCompleted: Traffic.attachDocument(textEdit.textDocument)

            // 选中范围变化时刷新底部字数统计。
            onSelectedTextChanged: Traffic.updateSelection(textEdit.selectionStart, textEdit.selectionEnd)
        }

        // 方向徽标：覆盖在 [RX]/[TX] 文字上的圆角底色与白色粗体标签（RX 绿、TX 蓝）。
        // 旧版按调色板 Base 亮度判断深浅，Ela 窗口下始终取深色组颜色，这里保持一致。
        Repeater {
            model: trafficView.visibleTags

            Rectangle {
                id: badge
                required property var modelData
                readonly property rect startRect: textEdit.positionToRectangle(modelData.position)
                readonly property rect endRect: textEdit.positionToRectangle(modelData.position + modelData.length)

                x: textEdit.x + startRect.x - 3
                y: textEdit.y + startRect.y + 1
                width: endRect.x - startRect.x + 6
                height: startRect.height - 2
                radius: 5
                color: modelData.received ? "#15803D" : "#1D4ED8"

                Text {
                    anchors.centerIn: parent
                    text: badge.modelData.received ? "[RX]" : "[TX]"
                    font.family: Theme.fontFamily
                    font.pointSize: Traffic.fontSize
                    font.bold: true
                    color: "white"
                }
            }
        }
    }

    // 空状态占位文字：与 QPlainTextEdit 占位一致，左上角起排。
    Text {
        x: contentFlickable.x + textEdit.leftPadding
        y: contentFlickable.y + textEdit.topPadding
        width: contentFlickable.width - textEdit.leftPadding - textEdit.rightPadding
        visible: Traffic.empty
        text: qsTr("连接设备后，收发数据将在这里显示\n使用Ctrl+滚轮缩放调节字体大小")
        wrapMode: Text.WordWrap
        font.family: Theme.fontFamily
        font.pointSize: Traffic.fontSize
        color: Theme.faint
    }
}
