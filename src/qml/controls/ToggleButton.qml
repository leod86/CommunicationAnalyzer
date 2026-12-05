// 开关按钮：外观同 FlatButton（高 32、圆角 4、1 像素描边），toggled 为真时主色填充、反色字。
// 选中状态由外部绑定 toggled 控制，按钮自身不切换。
import QtQuick
import QtQuick.Templates as T
import App

T.AbstractButton {
    id: control

    // 是否处于选中（开启）状态。
    property bool toggled: false

    implicitWidth: Math.max(32, Math.ceil(contentItem.implicitWidth) + 24)
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    padding: 0
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    opacity: enabled ? 1 : 0.45

    background: Rectangle {
        radius: Theme.controlRadius
        border.width: control.toggled ? 0 : 1
        border.color: Theme.controlBorder
        color: {
            if (control.toggled)
                return control.pressed ? Theme.primaryPress : (control.hovered ? Theme.primaryHover : Theme.primaryNormal)
            return control.pressed ? Theme.controlPressed : (control.hovered ? Theme.controlHover : Theme.control)
        }

        Behavior on color {
            ColorAnimation { duration: Theme.animFast }
        }
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: control.toggled ? Theme.accentText : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
