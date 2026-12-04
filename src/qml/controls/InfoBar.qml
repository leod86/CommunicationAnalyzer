// 信息栏：右上角悬浮提示条，支持 info/success/warning/error 四种类型与关闭按钮。
import QtQuick
import App

Rectangle {
    id: infoBar

    // 提示类型：info / success / warning / error。
    property string kind: "info"
    // 提示标题。
    property string title: ""
    // 提示正文。
    property string message: ""
    // 自动消失时间（毫秒）。
    property int timeout: 3000
    // 是否显示中。
    property bool shown: false

    // 提示标题文本。
    readonly property string barTitle: title
    // 提示正文文本。
    readonly property string barText: message
    // 类型对应的强调色。
    readonly property color kindColor: {
        if (kind === "success")
            return Theme.success
        if (kind === "warning")
            return Theme.caution
        if (kind === "error")
            return Theme.danger
        return Theme.accent
    }
    // 类型对应的图标码点。
    readonly property string kindGlyph: {
        if (kind === "success")
            return Icons.successIcon
        if (kind === "warning")
            return Icons.warning
        if (kind === "error")
            return Icons.error
        return Icons.infoOutline
    }

    // 弹出提示栏。
    function notify(notifyKind, notifyTitle, notifyText) {
        kind = notifyKind
        title = notifyTitle
        message = notifyText
        shown = true
        hideTimer.restart()
    }

    width: 300
    height: Math.max(64, contentItem.implicitHeight + 24)
    radius: Theme.radiusCard
    color: Theme.menuBackground
    border.width: 1
    border.color: Theme.cardBorder
    visible: opacity > 0.0
    opacity: shown ? 1.0 : 0.0
    y: shown ? 8 : -12

    Behavior on opacity {
        NumberAnimation { duration: Theme.animMove }
    }
    Behavior on y {
        NumberAnimation { duration: Theme.animMove; easing.type: Easing.OutCubic }
    }

    Timer {
        id: hideTimer
        interval: infoBar.timeout
        repeat: false
        onTriggered: infoBar.shown = false
    }

    Row {
        id: contentItem
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 10

        Text {
            text: infoBar.kindGlyph
            font.family: SystemTheme.iconFont
            font.pixelSize: 16
            color: infoBar.kindColor
        }

        Column {
            width: contentItem.width - 52
            spacing: 2

            Text {
                width: parent.width
                text: infoBar.barTitle
                visible: infoBar.barTitle !== ""
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                color: Theme.text
            }

            Text {
                width: parent.width
                text: infoBar.barText
                visible: infoBar.barText !== ""
                wrapMode: Text.Wrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: Theme.subtext
            }
        }
    }

    // 关闭按钮。
    Item {
        width: 24
        height: 24
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 6

        Text {
            anchors.centerIn: parent
            text: Icons.close
            font.family: SystemTheme.iconFont
            font.pixelSize: 10
            color: closeArea.containsMouse ? Theme.text : Theme.subtext
        }

        MouseArea {
            id: closeArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: {
                hideTimer.stop()
                infoBar.shown = false
            }
        }
    }
}
