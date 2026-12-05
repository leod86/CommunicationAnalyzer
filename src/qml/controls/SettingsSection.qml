// 设置分区：上方 22 高的类别标题行（小字：12 像素次要色图标 + 12 像素半粗次要色标题，间距 6，左缩 2），
// 与卡片间距 6；卡片圆角 6、CardFill 底、1 像素 CardBorder 描边，内放 SettingRow。
import QtQuick
import App

Column {
    id: section

    // 分区标题。
    property string title: ""
    // 标题图标码点。
    property string glyph: ""
    // 卡片内容（SettingRow 等）。
    default property alias rows: card.data

    spacing: 6

    Item {
        visible: section.title !== ""
        width: parent.width
        height: 22

        Row {
            x: 2
            anchors.verticalCenter: parent.verticalCenter
            spacing: 6

            Text {
                visible: section.glyph !== ""
                anchors.verticalCenter: parent.verticalCenter
                text: section.glyph
                font.family: SystemTheme.iconFont
                font.pixelSize: 12
                color: Theme.subtext
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: section.title
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                font.weight: Font.DemiBold
                color: Theme.subtext
            }
        }
    }

    Rectangle {
        width: parent.width
        height: card.implicitHeight
        radius: Theme.radiusCard
        color: Theme.cardFill
        border.width: 1
        border.color: Theme.cardBorder

        Column {
            id: card
            width: parent.width
        }
    }
}
