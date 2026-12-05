// 标题栏按钮：仿 ElaAppBar 中的 ElaToolButton（40x30，透明底，悬停 BasicHoverAlpha，选中 BasicSelectedAlpha，
// 按下 BasicPressAlpha）；closeStyle 时仿关闭用的 ElaIconButton（悬停 #E81123 底、白色图标）。
import QtQuick
import QtQuick.Templates as T
import App

T.AbstractButton {
    id: control

    // 按钮图标码点。
    property string glyph: Icons.minimize
    // 图标字号（Ela 工具按钮图标区 22 的 0.75 倍；关闭与最大化为 18 系列）。
    property int glyphSize: 16
    // 图标旋转角度（置顶按钮未选中时为 45）。
    property real glyphRotation: 0
    // 是否使用关闭样式。
    property bool closeStyle: false
    // 是否处于选中状态（置顶已开启、最大化按钮悬停等）。
    property bool active: false

    implicitWidth: Theme.captionButtonWidth
    implicitHeight: Theme.captionButtonHeight
    hoverEnabled: true

    background: Rectangle {
        radius: control.closeStyle ? 0 : Theme.radiusToolButton
        color: {
            if (control.closeStyle)
                return control.hovered ? Theme.statusDanger : "transparent"
            if (!control.enabled)
                return "transparent"
            if (control.pressed)
                return Theme.basicPressAlpha
            if (control.active)
                return Theme.basicSelectedAlpha
            return control.hovered ? Theme.basicHoverAlpha : "transparent"
        }
    }

    contentItem: Text {
        text: control.glyph
        font.family: SystemTheme.iconFont
        font.pixelSize: control.glyphSize
        rotation: control.glyphRotation
        color: {
            if (!control.enabled)
                return Theme.basicTextDisable
            if (control.closeStyle && control.hovered)
                return "#FFFFFF"
            return Theme.basicText
        }
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
