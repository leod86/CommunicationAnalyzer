// 工具按钮：透明底、图标在文字左侧。悬停为 HoverFill 底，按下为 PressFill 底，选中为主题色淡染底且图标取主色；
// 图标区 22 像素（字形 0.75 倍）。
// 选中状态由外部绑定 checked 控制，按钮自身不切换（保持 checkable 为 false）。
import QtQuick
import QtQuick.Templates as T
import App

T.AbstractButton {
    id: control

    // 图标码点。
    property string glyph: ""
    // 图标区边长（Ela 默认 22）。
    property int iconSize: 22
    // 兼容旧调用：图标字号，默认取图标区的 0.75 倍。
    property int glyphSize: Math.round(iconSize * 0.75)
    // 提示文字。
    property string tip: ""
    // 内容边距（Ela 为 6）。
    readonly property int contentMargin: 6

    implicitWidth: (glyph !== "" ? contentMargin * 2 + iconSize : contentMargin) + Math.ceil(textLabel.implicitWidth) + 5
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    padding: 0
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontCompact

    background: Rectangle {
        radius: Theme.radiusToolButton
        color: {
            if (!control.enabled)
                return "transparent"
            if (control.pressed)
                return Theme.pressFill
            if (control.checked)
                return Theme.accentTint
            return control.hovered ? Theme.hoverFill : "transparent"
        }
    }

    contentItem: Item {
        Text {
            id: glyphLabel
            x: control.contentMargin
            width: control.iconSize
            anchors.verticalCenter: parent.verticalCenter
            visible: control.glyph !== ""
            text: control.glyph
            horizontalAlignment: Text.AlignHCenter
            font.family: SystemTheme.iconFont
            font.pixelSize: control.glyphSize
            color: !control.enabled ? Theme.basicTextDisable : (control.checked ? Theme.accent : Theme.basicText)
        }

        Text {
            id: textLabel
            x: control.glyph !== "" ? control.contentMargin * 2 + control.iconSize : control.contentMargin
            width: Math.max(0, parent.width - x)
            anchors.verticalCenter: parent.verticalCenter
            text: control.text
            font: control.font
            color: control.enabled ? Theme.basicText : Theme.basicTextDisable
            elide: Text.ElideRight
        }
    }

    // 悬停提示。
    HoverTip {
        target: control
        text: control.tip
    }
}
