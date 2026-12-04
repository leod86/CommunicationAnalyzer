// 设置行：左侧标题与说明，右侧放置控件。
import QtQuick
import App

Item {
    id: settingRow

    // 设置项标题。
    property string title: ""
    // 设置项说明。
    property string description: ""
    // 右侧控件内容。
    default property alias controlContent: controlHost.data

    implicitHeight: Math.max(Theme.controlHeight, textColumn.implicitHeight)

    Column {
        id: textColumn
        anchors.left: parent.left
        anchors.right: controlHost.left
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Text {
            text: settingRow.title
            width: parent.width
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: Theme.text
        }

        Text {
            text: settingRow.description
            width: parent.width
            visible: settingRow.description !== ""
            wrapMode: Text.Wrap
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: Theme.subtext
        }
    }

    Row {
        id: controlHost
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8
    }
}
