// 选择框：下拉选择，弹出层使用菜单令牌配色。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import App

T.ComboBox {
    id: control

    // 下拉弹出层的最小宽度，用于长文本列表。
    property int popupMinWidth: 0
    // 弹出层是否展开，供调用方在展开期间挂起列表刷新。
    readonly property bool popupVisible: popup.visible

    implicitWidth: 180
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    // 禁用滚轮切换，避免滚动页面时误改参数。
    wheelEnabled: false
    leftPadding: 10
    rightPadding: 28
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody

    delegate: ItemDelegate {
        id: delegateItem
        required property int index
        width: delegateItem.ListView.view ? delegateItem.ListView.view.width : control.width
        height: Theme.controlHeight
        text: control.textAt(delegateItem.index)

        contentItem: Text {
            text: delegateItem.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: Theme.text
            verticalAlignment: Text.AlignVCenter
            leftPadding: 4
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: Theme.radiusMenuItem
            color: delegateItem.highlighted ? Theme.menuHover : "transparent"
        }
    }

    indicator: Text {
        x: control.width - width - 8
        y: (control.height - height) / 2
        text: Icons.chevronDown
        font.family: SystemTheme.iconFont
        font.pixelSize: 10
        rotation: control.popup.visible ? 90 : 0
        color: Theme.subtext
    }

    // T.ComboBox 已按 leftPadding/rightPadding 摆放 contentItem，这里不能再加一次内边距。
    contentItem: Text {
        text: control.displayText !== "" ? control.displayText
                                         : (control.currentIndex >= 0 ? control.textAt(control.currentIndex) : "")
        font: control.font
        color: Theme.text
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Theme.radiusControl
        color: control.pressed ? Theme.selection : (control.hovered ? Theme.hover : Theme.control)
        border.width: 1
        border.color: Theme.controlBorder
    }

    popup: Popup {
        y: control.height + 4
        width: Math.max(control.width, control.popupMinWidth)
        implicitHeight: contentItem.implicitHeight + 8
        padding: 4

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            boundsBehavior: Flickable.StopAtBounds
        }

        background: Rectangle {
            radius: Theme.radiusMenu
            color: Theme.menuBackground
            border.width: 1
            border.color: Theme.cardBorder
        }
    }
}
