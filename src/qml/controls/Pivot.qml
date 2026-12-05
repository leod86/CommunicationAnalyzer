// 标签切换条：仿 Win顺 PageTabs。高 36，每个标签宽为粗体文字宽度向上取整再加 24（左右各 12），
// 首个标签向左让出 12 使文字与上方内容左对齐；当前项粗体、正文色，其余为次要色；
// 悬停、按下为圆角 6 浅色底；当前项下方 16x3 主色胶囊标记，距底 1，切换时滑动 200ms。
pragma ComponentBehavior: Bound

import QtQuick
import App

Item {
    id: pivot

    // 标签文字列表。
    property var model: []
    // 当前下标。
    property int currentIndex: 0
    // 文字字号。
    property int textPixelSize: Theme.fontBody

    // 点击标签信号。
    signal pivotClicked(int index)

    implicitWidth: tabRow.implicitWidth - 12
    implicitHeight: 36

    Row {
        id: tabRow
        x: -12
        height: parent.height

        Repeater {
            id: tabRepeater
            model: pivot.model

            Rectangle {
                id: tab
                required property int index
                required property string modelData
                readonly property bool active: pivot.currentIndex === tab.index

                width: Math.ceil(boldMetrics.advanceWidth(tab.modelData)) + 24
                height: tabRow.height
                radius: Theme.radiusRow
                color: tabMouse.pressed ? Theme.pressFill : (tabMouse.containsMouse ? Theme.hoverFill : "transparent")

                FontMetrics {
                    id: boldMetrics
                    font.family: Theme.fontFamily
                    font.pixelSize: pivot.textPixelSize
                    font.bold: true
                }

                Text {
                    anchors.centerIn: parent
                    text: tab.modelData
                    font.family: Theme.fontFamily
                    font.pixelSize: pivot.textPixelSize
                    font.bold: tab.active
                    color: tab.active || tabMouse.containsMouse ? Theme.text : Theme.subtext
                }

                MouseArea {
                    id: tabMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: {
                        pivot.currentIndex = tab.index
                        pivot.pivotClicked(tab.index)
                    }
                }
            }
        }
    }

    // 当前项标记：16x3 主色胶囊。
    Rectangle {
        readonly property Item currentTab: tabRepeater.count > pivot.currentIndex && pivot.currentIndex >= 0
                                           ? tabRepeater.itemAt(pivot.currentIndex) : null
        visible: currentTab !== null
        x: currentTab ? tabRow.x + currentTab.x + (currentTab.width - width) / 2 : 0
        y: pivot.height - height - 1
        width: 16
        height: 3
        radius: 1.5
        color: Theme.accent

        Behavior on x {
            NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
        }
    }
}
