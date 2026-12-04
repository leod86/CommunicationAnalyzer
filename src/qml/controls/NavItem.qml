// 导航项：图标或图标+文字，选中时左侧显示强调色指示条。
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
        id: background
        anchors.fill: parent
        anchors.leftMargin: 4
        anchors.rightMargin: 4
        radius: Theme.radiusRow
        color: itemMouse.pressed ? Theme.selection
               : (navItem.selected ? Theme.hover
                  : (itemMouse.containsMouse ? Theme.hover : "transparent"))
    }

    // 选中指示条：左侧 3x16 强调色竖条。
    Rectangle {
        anchors.left: background.left
        anchors.verticalCenter: parent.verticalCenter
        width: 3
        height: 16
        radius: 1.5
        color: Theme.accent
        visible: navItem.selected
    }

    Text {
        id: iconText
        anchors.left: parent.left
        anchors.leftMargin: navItem.compact ? (parent.width - width) / 2 : 18
        anchors.verticalCenter: parent.verticalCenter
        text: navItem.glyph
        font.family: SystemTheme.iconFont
        font.pixelSize: 15
        color: navItem.selected ? Theme.accent : Theme.text
    }

    Text {
        anchors.left: iconText.right
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        text: navItem.label
        elide: Text.ElideRight
        visible: !navItem.compact
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        color: Theme.text
    }

    MouseArea {
        id: itemMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: navItem.clicked()
    }
}
