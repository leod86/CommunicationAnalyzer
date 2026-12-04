// 输入框：单行文本输入，control 底色，聚焦时显示强调色下划线。
import QtQuick
import QtQuick.Templates as T
import App

T.TextField {
    id: control

    implicitWidth: 220
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    padding: 8
    leftPadding: 10
    rightPadding: 10
    color: Theme.text
    placeholderTextColor: Theme.faint
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    verticalAlignment: TextInput.AlignVCenter

    background: Rectangle {
        radius: Theme.radiusControl
        color: Theme.control
        border.width: 1
        border.color: control.activeFocus ? Theme.accent : Theme.controlBorder

        // 聚焦下划线。
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 2
            radius: 1
            color: Theme.accent
            visible: control.activeFocus
        }
    }
}
