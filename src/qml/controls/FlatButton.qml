// 扁平按钮：次要按钮（control 底）与主要按钮（accentFill 底、白字）。
import QtQuick
import QtQuick.Templates as T
import App

T.Button {
    id: control

    // 是否为主要按钮。
    property bool accent: false

    implicitWidth: Math.max(88, contentItem.implicitWidth + 28)
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    padding: 0
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody

    background: Rectangle {
        radius: Theme.radiusControl
        color: {
            if (control.accent) {
                if (control.pressed)
                    return Qt.darker(Theme.accentFill, 1.15)
                return control.hovered ? Qt.lighter(Theme.accentFill, 1.08) : Theme.accentFill
            }
            if (control.pressed)
                return Theme.selection
            return control.hovered ? Theme.hover : Theme.control
        }
        border.width: control.accent ? 0 : 1
        border.color: Theme.controlBorder
        opacity: control.enabled ? 1.0 : 0.5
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
