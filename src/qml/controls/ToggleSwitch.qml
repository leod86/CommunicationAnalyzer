// 开关：仿 Win顺 ToggleSwitch。左侧“开/关”文字（宽度取两者较宽者，右对齐，与轨道间距 10），
// 右侧 40x20 胶囊轨道：关闭时透明底、1 像素次要文字色描边、12 像素次要色圆钮靠左 4；
// 开启时主色填充、白色圆钮靠右 4；悬停或按下时圆钮放大到 14。
import QtQuick
import QtQuick.Templates as T
import App

T.Switch {
    id: control

    // 是否在左侧显示“开/关”文字。
    property bool word: true

    implicitWidth: (word ? wordLabel.width + 10 : 0) + 40
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    padding: 0
    spacing: 0
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody

    contentItem: Text {
        id: wordLabel
        visible: control.word
        width: Math.ceil(Math.max(wordMetrics.advanceWidth(qsTr("开")), wordMetrics.advanceWidth(qsTr("关"))))
        height: control.height
        text: control.checked ? qsTr("开") : qsTr("关")
        font: control.font
        color: Theme.text
        horizontalAlignment: Text.AlignRight
        verticalAlignment: Text.AlignVCenter

        FontMetrics {
            id: wordMetrics
            font: control.font
        }
    }

    indicator: Rectangle {
        x: control.width - width
        y: Math.round((control.height - height) / 2)
        width: 40
        height: 20
        radius: height / 2
        color: control.checked ? (control.pressed ? Theme.primaryPress : control.hovered ? Theme.primaryHover : Theme.accentFill)
                               : (control.hovered ? Theme.controlHover : "transparent")
        border.width: control.checked ? 0 : 1
        border.color: Theme.subtext

        Behavior on color {
            ColorAnimation { duration: 120 }
        }

        Rectangle {
            readonly property real size: control.hovered || control.pressed ? 14 : 12
            width: control.pressed ? 17 : size
            height: size
            radius: size / 2
            y: (parent.height - height) / 2
            x: control.checked ? parent.width - width - 4 : 4
            color: control.checked ? Theme.accentText : Theme.subtext

            Behavior on x {
                NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
            }
            Behavior on width {
                NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
            }
            Behavior on height {
                NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
            }
        }
    }
}
