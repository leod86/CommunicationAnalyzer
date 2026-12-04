// 复选框：18x18 方框，选中时使用强调色填充并显示对勾。
import QtQuick
import QtQuick.Templates as T
import App

T.CheckBox {
    id: control

    implicitWidth: Math.max(implicitBackgroundWidth + leftInset + rightInset,
                            implicitContentWidth + leftPadding + rightPadding)
    implicitHeight: 24
    hoverEnabled: true
    leftPadding: 0
    spacing: 8
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody

    indicator: Rectangle {
        id: box
        implicitWidth: 18
        implicitHeight: 18
        x: control.leftPadding
        y: (control.height - height) / 2
        radius: Theme.radiusSmallControl
        color: control.checked ? Theme.accentFill : (control.hovered ? Theme.hover : Theme.control)
        border.width: 1
        border.color: control.checked ? Theme.accentFill : Theme.controlBorder

        Text {
            anchors.centerIn: parent
            text: Icons.accept
            visible: control.checked
            font.family: SystemTheme.iconFont
            font.pixelSize: 10
            color: Theme.accentText
        }
    }

    contentItem: Text {
        text: control.text
        font: control.font
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        leftPadding: control.indicator.width + control.spacing
        elide: Text.ElideRight
    }
}
