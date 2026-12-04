// 标题栏窗口按钮：最小化 / 最大化 / 关闭，基于 QtQuick.Templates 的 AbstractButton 自绘。
import QtQuick
import QtQuick.Templates as T
import App

T.AbstractButton {
    id: control

    // 按钮图标码点。
    property string glyph: Icons.minimize
    // 是否使用关闭样式（悬停变色）。
    property bool closeStyle: false

    implicitWidth: Theme.captionButtonWidth
    implicitHeight: Theme.titleBarHeight
    hoverEnabled: true
    font.family: SystemTheme.iconFont
    font.pixelSize: 10

    background: Rectangle {
        color: {
            if (control.closeStyle) {
                if (control.pressed)
                    return Theme.closePressed
                return control.hovered ? Theme.closeHover : "transparent"
            }
            if (control.pressed)
                return Theme.selection
            return control.hovered ? Theme.hover : "transparent"
        }
    }

    contentItem: Text {
        text: control.glyph
        font: control.font
        color: control.closeStyle && control.hovered ? Theme.accentText : Theme.text
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
