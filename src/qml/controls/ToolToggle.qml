// 工具开关按钮：图标加文字的小按钮，无边框，选中时强调色文字与浅色底（参照 Ela 工具按钮）。
import QtQuick
import QtQuick.Templates as T
import App

T.AbstractButton {
    id: control

    // 图标码点。
    property string glyph: ""
    // 图标字号。
    property int glyphSize: 12
    // 选中状态由外部绑定 checked 控制，按钮自身不切换（保持 checkable 为 false）。
    // 提示文字。
    property string tip: ""

    implicitWidth: Math.max(64, contentRow.implicitWidth + 20)
    implicitHeight: 30
    hoverEnabled: true
    padding: 0
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontCaption

    background: Rectangle {
        radius: Theme.radiusControl
        color: {
            if (control.checked)
                return (control.hovered || control.pressed) ? Theme.hover : Theme.selection
            return control.pressed ? Theme.selection : (control.hovered ? Theme.hover : "transparent")
        }
        opacity: control.enabled ? 1.0 : 0.5
    }

    contentItem: Row {
        id: contentRow
        anchors.centerIn: parent
        spacing: 6

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: control.glyph
            visible: control.glyph !== ""
            font.family: SystemTheme.iconFont
            font.pixelSize: control.glyphSize
            color: control.checked ? Theme.accent : Theme.subtext
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: control.text
            font: control.font
            color: control.checked ? Theme.accent : Theme.text
            elide: Text.ElideRight
        }
    }

    // 悬停提示。
    HoverTip {
        target: control
        text: control.tip
    }
}
