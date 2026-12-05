// 选择框：仿 Win顺 ChoiceBox。高 32、圆角 4、1 像素描边，悬停换底色，展开时箭头翻转；
// 弹出层圆角 8、内边距 4，选项高 36、圆角 4，当前项带 3x16 主色竖标记。
// 鼠标停留后自动展开，离开框和弹出层后自动收起（可在设置中关闭，UiSettings.hoverOpenDropdown）。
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
    // 鼠标是否停留在弹出层上。
    property bool popupHovered: false
    // 悬停自动展开是否可用：鼠标仍在框内时收起后不再自动展开，移出后恢复。
    property bool hoverOpenArmed: true
    // 左右阴影区宽度（无阴影区，保留属性供布局引用）。
    readonly property int sideInset: 0
    // 弹出项高度。
    property int itemHeight: 36

    onHoveredChanged: {
        if (!hovered)
            hoverOpenArmed = true
    }

    // 鼠标移入后短暂停留即自动展开下拉列表。
    Timer {
        id: hoverOpenTimer
        interval: 250
        running: UiSettings.hoverOpenDropdown && control.hovered && control.hoverOpenArmed && control.enabled
                 && !control.popup.visible
        onTriggered: {
            if (control.count > 0)
                control.popup.open()
        }
    }

    // 鼠标离开选择框和弹出层一段时间后自动收起。
    Timer {
        interval: 350
        running: UiSettings.hoverOpenDropdown && control.popup.visible && !control.hovered && !control.popupHovered
        onTriggered: control.popup.close()
    }

    implicitWidth: 180
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    // 禁用滚轮切换，避免滚动页面时误改参数。
    wheelEnabled: false
    leftPadding: 12
    rightPadding: 34
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody

    delegate: T.ItemDelegate {
        id: delegateItem
        required property int index
        width: delegateItem.ListView.view ? delegateItem.ListView.view.width : control.width
        height: control.itemHeight
        hoverEnabled: true
        text: control.textAt(delegateItem.index)
        highlighted: control.highlightedIndex === delegateItem.index

        readonly property bool isCurrent: control.currentIndex === delegateItem.index

        contentItem: Text {
            leftPadding: 12
            text: delegateItem.text
            font: control.font
            color: Theme.basicText
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: Theme.controlRadius
            color: {
                if (delegateItem.isCurrent)
                    return delegateItem.hovered ? Theme.basicSelectedHoverAlpha : Theme.basicSelectedAlpha
                return delegateItem.hovered ? Theme.basicHoverAlpha : "transparent"
            }

            // 选中项主色竖标记。
            Rectangle {
                visible: delegateItem.isCurrent
                x: 0
                y: (parent.height - height) / 2
                width: 3
                height: Math.min(16, parent.height - 8)
                radius: 1.5
                color: Theme.primaryNormal
            }
        }
    }

    // 展开箭头：AngleDown 14px，展开时翻转。
    indicator: Text {
        x: control.width - width - 12
        y: (control.height - height) / 2
        text: Icons.angleDown
        font.family: SystemTheme.iconFont
        font.pixelSize: 14
        rotation: control.popup.visible ? -180 : 0
        color: control.enabled ? Theme.basicText : Theme.basicTextDisable

        Behavior on rotation {
            NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
        }
    }

    // T.ComboBox 已按 leftPadding/rightPadding 摆放 contentItem，这里不能再加一次内边距。
    contentItem: Text {
        text: control.displayText !== "" ? control.displayText
                                         : (control.currentIndex >= 0 ? control.textAt(control.currentIndex) : "")
        font: control.font
        color: control.enabled ? Theme.basicText : Theme.basicTextDisable
        verticalAlignment: Text.AlignVCenter
        // Ela 选择框文本超长时直接截断，不显示省略号。
        clip: true
    }

    background: Rectangle {
        radius: Theme.controlRadius
        border.width: 1
        border.color: Theme.controlBorder
        color: !control.enabled ? Theme.basicDisable
               : control.pressed ? Theme.controlPressed
               : (control.hovered || control.popup.visible) ? Theme.controlHover : Theme.control
    }

    popup: T.Popup {
        y: control.height + 4
        x: 0
        width: Math.max(control.width, control.popupMinWidth)
        implicitHeight: Math.min(contentItem.implicitHeight, control.itemHeight * 10) + 8
        topPadding: 4
        bottomPadding: 4
        leftPadding: 4
        rightPadding: 4

        onClosed: {
            control.popupHovered = false
            if (control.hovered)
                control.hoverOpenArmed = false
        }

        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 150 }
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: control.popup.visible ? control.delegateModel : null
            currentIndex: control.highlightedIndex
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ThinScrollBar {}

            // 跟踪鼠标是否在弹出层内，用于离开后自动收起。
            HoverHandler {
                onHoveredChanged: control.popupHovered = hovered
            }
        }

        background: Rectangle {
            radius: Theme.radiusMenu
            color: Theme.popupBase
            border.width: 1
            border.color: Theme.popupBorder
        }
    }
}
