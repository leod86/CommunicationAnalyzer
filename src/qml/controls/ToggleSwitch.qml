// 开关：40x20 胶囊形开关，开启时使用强调色。
import QtQuick
import QtQuick.Templates as T
import App

T.Switch {
    id: control

    implicitWidth: 40
    implicitHeight: 20
    hoverEnabled: true
    padding: 0

    indicator: Rectangle {
        implicitWidth: 40
        implicitHeight: 20
        x: control.leftPadding
        y: (control.height - height) / 2
        radius: height / 2
        color: control.checked ? Theme.accentFill : (control.hovered ? Theme.hover : Theme.control)
        border.width: 1
        border.color: control.checked ? "transparent" : Theme.controlBorder

        Behavior on color {
            ColorAnimation { duration: Theme.animFast }
        }

        Rectangle {
            id: knob
            width: 12
            height: 12
            radius: height / 2
            y: (parent.height - height) / 2
            x: control.checked ? parent.width - width - 4 : 4
            color: control.checked ? Theme.accentText : Theme.subtext

            Behavior on x {
                NumberAnimation { duration: Theme.animFast; easing.type: Easing.OutCubic }
            }
        }
    }

    contentItem: Text {
        text: control.text
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        leftPadding: control.indicator.width + 8
        visible: control.text !== ""
    }
}
