// 细滚动条：Fluent 风格细滚动条，配合 ScrollView / Flickable 使用。
import QtQuick
import QtQuick.Templates as T
import App

T.ScrollBar {
    id: control

    implicitWidth: 8
    implicitHeight: 8
    padding: 2
    visible: control.size < 1.0
    orientation: Qt.Vertical

    contentItem: Rectangle {
        implicitWidth: 4
        implicitHeight: 4
        radius: 2
        color: control.pressed ? Theme.subtext : (control.hovered ? Theme.faint : Theme.controlBorder)

        Behavior on color {
            ColorAnimation { duration: Theme.animFast }
        }
    }

    background: Item {}
}
