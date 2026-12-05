// 按钮：仿 Win顺 FlatButton。高 32、圆角 4、1 像素描边，文字左右各留 12；
// 悬停、按下换底色；accent 为真时以主色填充、反色字（主要按钮）。
import QtQuick
import QtQuick.Templates as T
import App

T.Button {
    id: control

    // 是否以主色填充（主要按钮）。
    property bool accent: false

    implicitWidth: Math.max(32, Math.ceil(contentItem.implicitWidth) + 24)
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    padding: 0
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    opacity: enabled ? 1 : 0.45

    background: Rectangle {
        radius: Theme.controlRadius
        border.width: control.accent ? 0 : 1
        border.color: Theme.controlBorder
        color: {
            if (control.accent)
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
        color: control.accent ? Theme.accentText : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
