// 分栏手柄：透明底，中部一段圆角短线作为拖动提示，悬停或拖动时换为主题色。
// vertical 为 true 时用于上下分栏（手柄横向），否则用于左右分栏；也可单独使用，由 active 控制高亮。
import QtQuick
import QtQuick.Controls
import App

Item {
    id: grip

    // 是否为上下分栏的手柄。
    property bool vertical: false
    // 外部驱动的高亮（不在 SplitView 中使用时由拖动区域设置）。
    property bool active: false

    implicitWidth: vertical ? 0 : 10
    implicitHeight: vertical ? 10 : 0

    Rectangle {
        anchors.centerIn: parent
        width: grip.vertical ? 36 : 3
        height: grip.vertical ? 3 : 36
        radius: 1.5
        color: (grip.active || grip.SplitHandle.hovered || grip.SplitHandle.pressed) ? Theme.primaryNormal : Theme.basicBorderDeep
    }
}
