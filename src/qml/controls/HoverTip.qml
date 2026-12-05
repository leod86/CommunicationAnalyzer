// 悬停提示：鼠标悬停目标后延时弹出的小提示气泡，基于 T.ToolTip 弹层，显示在目标下方。
import QtQuick
import QtQuick.Templates as T
import App

Item {
    id: hoverTip

    // 提示目标项：控件用 hovered，MouseArea 需开启 hoverEnabled 并用 containsMouse。
    property var target: null
    // 提示文本，为空时不显示。
    property string text: ""
    // 出现延时（毫秒）。
    property int delay: 500

    // 目标当前是否处于悬停。
    property bool targetHovered: false

    implicitWidth: 0
    implicitHeight: 0

    // 读取目标的悬停状态。
    function updateHover() {
        if (!hoverTip.target) {
            hoverTip.targetHovered = false
            return
        }
        if (hoverTip.target.hovered !== undefined)
            hoverTip.targetHovered = hoverTip.target.hovered
        else
            hoverTip.targetHovered = hoverTip.target.containsMouse === true
    }

    onTargetChanged: updateHover()

    // 两种悬停信号只会命中其一。
    Connections {
        target: hoverTip.target
        enabled: hoverTip.target !== null
        ignoreUnknownSignals: true
        function onHoveredChanged() { hoverTip.updateHover() }
        function onContainsMouseChanged() { hoverTip.updateHover() }
    }

    T.ToolTip {
        id: bubble
        parent: hoverTip.target
        // 目标的下拉弹出层展开时不显示，避免与下拉列表重叠。
        visible: hoverTip.targetHovered && hoverTip.text !== ""
                 && !(hoverTip.target && hoverTip.target.popupVisible === true)
        delay: hoverTip.delay
        text: hoverTip.text
        x: parent ? (parent.width - width) / 2 : 0
        y: parent ? parent.height + 6 : 0
        margins: 6
        padding: 0
        leftPadding: 8
        rightPadding: 8
        topPadding: 5
        bottomPadding: 5
        closePolicy: T.Popup.NoAutoClose

        contentItem: Text {
            text: bubble.text
            wrapMode: Text.Wrap
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: Theme.text
        }

        background: Rectangle {
            implicitWidth: 0
            radius: Theme.radiusControl
            color: Theme.menuBackground
            border.width: 1
            border.color: Theme.cardBorder
        }

        // T.ToolTip 没有默认隐式尺寸，按文字计算；限制宽度，过长文字自动换行。
        implicitWidth: Math.min(contentItem.implicitWidth + leftPadding + rightPadding, 420)
        implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    }
}
