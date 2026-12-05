// 设置分区：仿 Win顺 SettingsSection。上方 26 高的标题行（16 像素主色图标 + 粗体正文字号标题，间距 8），
// 与卡片间距 8；卡片圆角 6、CardFill 底、1 像素 CardBorder 描边，内放 SettingRow。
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

    spacing: 8

    Item {
        visible: section.title !== ""
        width: parent.width
        height: 26

        Row {
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            Text {
                visible: section.glyph !== ""
                anchors.verticalCenter: parent.verticalCenter
                text: section.glyph
                font.family: SystemTheme.iconFont
                font.pixelSize: 16
                color: Theme.accent
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: section.title
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                font.bold: true
                color: Theme.text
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
