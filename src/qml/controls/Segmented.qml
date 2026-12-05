// 分段选择：仿 Win顺 ScopeTabs（带轨道样式）。圆角 8 的浅灰轨道内边距 3，各段高 28、间距 2、
// 文字左右各留 12；当前段为 ChipActive 底、1 像素描边、圆角 6，悬停段为浅色底。
pragma ComponentBehavior: Bound

import QtQuick
import App

Rectangle {
    id: segmented

    // 各段文字。
    property var labels: []
    // 当前段下标。
    property int current: 0
    // 段高。
    property int tabHeight: 28

    // 点击某段时发出。
    signal activated(int index)

    implicitWidth: row.implicitWidth + 6
    implicitHeight: tabHeight + 6
    radius: Theme.radiusLargeCard
    color: Theme.track

    Row {
        id: row
        x: 3
        y: 3
        spacing: 2

        Repeater {
            model: segmented.labels

            Rectangle {
                id: tab
                required property int index
                required property string modelData
                readonly property bool active: index === segmented.current

                width: Math.ceil(label.implicitWidth) + 24
                height: segmented.tabHeight
                radius: Theme.radiusCard
                color: active ? Theme.chipActive : (tabMouse.containsMouse ? Theme.basicHoverAlpha : "transparent")
                border.width: active ? 1 : 0
                border.color: Theme.chipBorder

                Behavior on color {
                    ColorAnimation { duration: Theme.animFast }
                }

                Text {
                    id: label
                    anchors.centerIn: parent
                    text: tab.modelData
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontBody
                    color: tab.active || tabMouse.containsMouse ? Theme.text : Theme.subtext
                }

                MouseArea {
                    id: tabMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: segmented.activated(tab.index)
                }
            }
        }
    }
}
