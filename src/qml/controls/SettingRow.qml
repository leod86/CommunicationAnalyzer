// 设置行：仿 Win顺 SettingRow。左右内缩 18、上下各留 14；左侧为正文字号标题与说明字号次要色描述（间距 3），
// 右侧为控件（与文字至少相隔 24）；非首行顶部画 1 像素分隔线。
import QtQuick
import App

Item {
    id: row

    // 行标题。
    property string title: ""
    // 行描述。
    property string description: ""
    // 右侧控件。
    default property alias trailing: trailingRow.data

    width: parent ? parent.width : 0
    implicitHeight: Math.max(texts.implicitHeight, trailingRow.implicitHeight) + 28

    // 分隔线：首行不画。
    Rectangle {
        visible: row.y > 0
        x: 1
        width: parent.width - 2
        height: 1
        color: Theme.divider
    }

    Column {
        id: texts
        anchors.left: parent.left
        anchors.leftMargin: 18
        anchors.right: trailingRow.left
        anchors.rightMargin: 24
        anchors.verticalCenter: parent.verticalCenter
        spacing: 3

        Text {
            width: parent.width
            text: row.title
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: Theme.text
            wrapMode: Text.Wrap
        }

        Text {
            visible: row.description !== ""
            width: parent.width
            text: row.description
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: Theme.subtext
            wrapMode: Text.Wrap
        }
    }

    Row {
        id: trailingRow
        anchors.right: parent.right
        anchors.rightMargin: 18
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8
    }
}
