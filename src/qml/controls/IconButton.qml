// 图标按钮：仿 ElaIconButton，透明底，悬停或选中时 BasicHoverAlpha 底，图标为 BasicText。
import QtQuick
import QtQuick.Templates as T
import App

T.AbstractButton {
    id: control

    // 图标码点。
    property string glyph: ""
    // 图标字号。
    property int glyphSize: 15
    // 图标颜色（悬停时同色）。
    property color glyphColor: Theme.basicText
    // 是否保持选中底色。
    property bool selected: false
    // 圆角（Ela 默认 0）。
    property int radius: 0

    implicitWidth: 32
    implicitHeight: 32
    hoverEnabled: true

    background: Rectangle {
        radius: control.radius
        color: (control.selected || (control.enabled && control.hovered)) ? Theme.basicHoverAlpha : "transparent"
    }

    contentItem: Text {
        text: control.glyph
        font.family: SystemTheme.iconFont
        font.pixelSize: control.glyphSize
        color: control.enabled ? control.glyphColor : Theme.basicTextDisable
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
