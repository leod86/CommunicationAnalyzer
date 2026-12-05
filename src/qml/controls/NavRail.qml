// 左侧导航栏：仿 Win顺 设置窗口分类列表。项左右内缩 12、顶部留 8、项间距 4；顶部为页面节点，底部为页脚节点
// （设置、关于）；宽度按显示模式切换：1 最小（隐藏）、2 紧凑（60）、3 展开（236），切换时宽度动画 255ms。
pragma ComponentBehavior: Bound

import QtQuick
import App

Item {
    id: navRail

    // 当前选中项下标（对应 StackLayout 的 index）。
    property int currentIndex: 0
    // 显示模式：1 最小，2 紧凑，3 展开。
    property int displayMode: 2
    // 页面节点模型：glyph 图标码点，label 文本。
    property var topModel: []
    // 选中项变化信号。
    signal itemSelected(int index)

    readonly property bool compact: displayMode !== 3
    readonly property int targetWidth: displayMode === 1 ? 0 : (displayMode === 2 ? Theme.navCompactWidth : Theme.navWidth)

    implicitWidth: targetWidth
    clip: true

    Behavior on implicitWidth {
        NumberAnimation {
            duration: Theme.animMove
            easing.type: Easing.OutCubic
        }
    }

    Column {
        id: topColumn
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: 8
        anchors.leftMargin: 12
        anchors.rightMargin: 12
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

    // 页脚节点。
    Column {
        id: bottomColumn
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottomMargin: 12
        anchors.leftMargin: 12
        anchors.rightMargin: 12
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
    }
}
