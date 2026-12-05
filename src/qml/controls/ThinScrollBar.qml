// 细滚动条：仿 ElaScrollBar 浮动样式。平时隐藏，滚动或悬停时淡入；滑块为 ScrollBarHandle 色，
// 悬停时由细线展开为宽滑块。配合 ScrollView / Flickable 使用。
import QtQuick
import QtQuick.Templates as T
import App

T.ScrollBar {
    id: control

    implicitWidth: 10
    implicitHeight: 10
    padding: 2
    visible: control.size < 1.0
    orientation: Qt.Vertical
    hoverEnabled: true

    contentItem: Item {
        implicitWidth: 6
        implicitHeight: 6
        opacity: (control.active || control.hovered || control.pressed) ? 1.0 : 0.0

        Behavior on opacity {
            NumberAnimation { duration: 250 }
        }

        Rectangle {
            property real thickness: (control.hovered || control.pressed) ? 6 : 3
            x: control.orientation === Qt.Vertical ? parent.width - thickness : 0
            y: control.orientation === Qt.Vertical ? 0 : parent.height - thickness
            width: control.orientation === Qt.Vertical ? thickness : parent.width
            height: control.orientation === Qt.Vertical ? parent.height : thickness
            radius: thickness / 2
            color: Theme.scrollBarHandle

            Behavior on thickness {
                NumberAnimation { duration: Theme.animFast }
            }
        }
    }

    background: Item {}
}
