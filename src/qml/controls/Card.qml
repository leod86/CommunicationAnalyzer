// 卡片：内容分组容器，使用 cardFill 底色与 cardBorder 描边。
import QtQuick
import App

Rectangle {
    id: card

    // 卡片内容默认值。
    default property alias content: contentColumn.data
    // 内边距。
    property int padding: 16
    // 内容间距。
    property int spacing: 12

    implicitWidth: 320
    implicitHeight: contentColumn.implicitHeight + padding * 2
    radius: Theme.radiusCard
    color: Theme.cardFill
    border.width: 1
    border.color: Theme.cardBorder

    Column {
        id: contentColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: card.padding
        spacing: card.spacing
    }
}
