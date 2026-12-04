// 图标按钮：正方形图标按钮，悬停高亮。
import QtQuick
import QtQuick.Templates as T
import App

T.AbstractButton {
    id: control

    // 图标码点。
    property string glyph: ""
    // 图标字号。
    property int glyphSize: 16
    // 图标颜色。
    property color glyphColor: Theme.text

    implicitWidth: 32
    implicitHeight: 32
    hoverEnabled: true

    background: Rectangle {
        radius: Theme.radiusControl
        color: control.pressed ? Theme.selection : (control.hovered ? Theme.hover : "transparent")
    }

    contentItem: Text {
        text: control.glyph
        font.family: SystemTheme.iconFont
        font.pixelSize: control.glyphSize
        color: control.glyphColor
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
