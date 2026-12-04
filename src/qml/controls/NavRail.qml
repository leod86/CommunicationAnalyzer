// 左侧导航栏：顶部主功能入口，底部设置与关于，支持折叠为窄栏。
pragma ComponentBehavior: Bound

import QtQuick
import App

Rectangle {
    id: navRail

    // 当前选中项下标（对应 StackLayout 的 index）。
    property int currentIndex: 0
    // 是否折叠为窄栏。
    property bool compact: false
    // 导航项模型：glyph 图标码点，label 文本，侧边栏底部项单独列出。
    property var topModel: []
    // 底部导航项模型（设置、关于）。
    property var bottomModel: []
    // 选中项变化信号。
    signal itemSelected(int index)
    // 折叠状态变化信号。
    signal compactToggled()

    implicitWidth: compact ? Theme.navCompactWidth : Theme.navWidth
    color: Theme.background

    Behavior on implicitWidth {
        NumberAnimation {
            duration: Theme.animMove
            easing.type: Easing.OutCubic
        }
    }

    // 分隔线。
    Rectangle {
        anchors.right: parent.right
        width: 1
        height: parent.height
        color: Theme.cardBorder
        // Mica 下导航与内容共用背景，不画分隔线。
        visible: !Theme.mica
    }

    Column {
        id: topColumn
        anchors.top: parent.top
        anchors.topMargin: 8
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 4

        Repeater {
            model: navRail.topModel
            delegate: NavItem {
                required property int index
                required property var modelData
                width: topColumn.width
                compact: navRail.compact
                glyph: modelData.glyph
                label: modelData.label
                selected: navRail.currentIndex === index
                onClicked: navRail.itemSelected(index)
            }
        }
    }

    Column {
        id: bottomColumn
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: 4

        NavItem {
            width: bottomColumn.width
            compact: navRail.compact
            glyph: Icons.settings
            label: qsTr("设置")
            selected: navRail.currentIndex === navRail.topModel.length
            onClicked: navRail.itemSelected(navRail.topModel.length)
        }

        NavItem {
            width: bottomColumn.width
            compact: navRail.compact
            glyph: Icons.info
            label: qsTr("关于")
            selected: navRail.currentIndex === navRail.topModel.length + 1
            onClicked: navRail.itemSelected(navRail.topModel.length + 1)
        }

        // 折叠按钮。
        NavItem {
            width: bottomColumn.width
            compact: navRail.compact
            glyph: navRail.compact ? Icons.chevronRight : Icons.chevronLeft
            label: qsTr("折叠")
            onClicked: navRail.compactToggled()
        }
    }
}
