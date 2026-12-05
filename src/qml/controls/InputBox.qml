// 输入框：仿 Win顺 InputField。高 32、圆角 4、1 像素描边，底色随悬停/聚焦变化，聚焦时底部 2 像素主色线。
import QtQuick
import QtQuick.Templates as T
import App

T.TextField {
    id: control

    // 是否显示清除按钮（输入非空且悬停或聚焦时出现）。
    property bool clearButtonEnabled: false

    implicitWidth: 220
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    padding: 0
    leftPadding: 10
    // 清除按钮出现时为其让出右侧空间。
    rightPadding: clearButtonEnabled && text !== "" && !readOnly ? 30 : 10
    color: Theme.basicText
    placeholderTextColor: Theme.basicDetailsText
    selectionColor: Theme.primaryNormal
    selectedTextColor: Theme.basicTextInvert
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody
    verticalAlignment: TextInput.AlignVCenter
    selectByMouse: true

    background: Rectangle {
        radius: Theme.controlRadius
        border.width: 1
        border.color: Theme.controlBorder
        color: control.activeFocus ? Theme.dialogBase : (control.hovered ? Theme.controlHover : Theme.control)

        // 聚焦时底部 2 像素主色线。
        Rectangle {
            visible: control.activeFocus
            anchors.bottom: parent.bottom
            x: 1
            width: parent.width - 2
            height: 2
            radius: Theme.lineRadius
            color: Theme.primaryNormal
        }
    }

    // 占位文字（Templates 版 TextField 不自带绘制）。
    Text {
        x: control.leftPadding
        width: control.width - control.leftPadding - control.rightPadding
        anchors.verticalCenter: parent.verticalCenter
        visible: control.text === "" && control.preeditText === ""
        text: control.placeholderText
        font: control.font
        color: control.placeholderTextColor
        horizontalAlignment: control.horizontalAlignment
        elide: Text.ElideRight
    }

    // 清除按钮：有内容时显示的小叉，悬停时出现圆角底色。
    Rectangle {
        anchors.right: parent.right
        anchors.rightMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        width: 24
        height: 24
        radius: Theme.controlRadius
        visible: control.clearButtonEnabled && control.text !== "" && !control.readOnly
        color: clearMouse.pressed ? Theme.basicPressAlpha : (clearMouse.containsMouse ? Theme.basicHoverAlpha : "transparent")

        Text {
            anchors.centerIn: parent
            text: Icons.close
            font.family: SystemTheme.iconFont
            font.pixelSize: 10
            color: Theme.subtext
        }

        MouseArea {
            id: clearMouse
            anchors.fill: parent
            hoverEnabled: true
            onClicked: {
                control.clear()
                control.textEdited()
                control.forceActiveFocus()
            }
        }
    }
}
