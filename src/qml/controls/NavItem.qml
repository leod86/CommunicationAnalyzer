// 导航项：仿 Win顺 设置窗口分类项。高 36、圆角 6；选中为主题色淡染底，左缘 3x16 主色竖条，
// 悬停、按下为浅色底；18 像素图标中心距左 24（紧凑模式居中），文字距左 48、正文字号。
import QtQuick
import App

Item {
    id: navItem

    // 图标码点。
    property string glyph: ""
    // 显示文本。
    property string label: ""
    // 是否选中。
    property bool selected: false
    // 是否折叠为仅图标。
    property bool compact: false

    signal clicked()

    implicitHeight: Theme.navItemHeight

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusRow
        color: {
            if (itemMouse.pressed)
                return Theme.pressFill
            if (navItem.selected)
                return Theme.accentTint
            return itemMouse.containsMouse ? Theme.hoverFill : "transparent"
        }

        Behavior on color {
            ColorAnimation { duration: Theme.animFast }
        }
    }

    // 选中标记：左缘 3x16 主色竖条。
    Rectangle {
        x: 0
        anchors.verticalCenter: parent.verticalCenter
        width: 3
        height: Math.min(16, parent.height - 8)
        radius: 1.5
        color: Theme.accent
        visible: navItem.selected
    }

    Text {
        x: navItem.compact ? (parent.width - width) / 2 : 24 - width / 2
        anchors.verticalCenter: parent.verticalCenter
        text: navItem.glyph
        font.family: SystemTheme.iconFont
        font.pixelSize: 18
        color: itemMouse.pressed ? Theme.subtext : Theme.text
    }

    Text {
        x: 48
        width: Math.max(0, parent.width - 48 - 12)
        anchors.verticalCenter: parent.verticalCenter
        text: navItem.label
        elide: Text.ElideRight
        visible: !navItem.compact
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        color: itemMouse.pressed ? Theme.subtext : Theme.text
    }

    MouseArea {
        id: itemMouse
        anchors.fill: parent
        hoverEnabled: true
        onClicked: navItem.clicked()
    }

    HoverTip {
        target: itemMouse
        text: navItem.compact ? navItem.label : ""
    }
}
