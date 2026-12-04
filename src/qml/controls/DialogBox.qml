// 对话框：模态遮罩 + 居中卡片，底部两个操作按钮，用于确认与提示。
import QtQuick
import App

Item {
    id: dialogBox

    // 对话框标题。
    property string title: ""
    // 对话框正文。
    property string text: ""
    // 确认按钮文本。
    property string acceptText: qsTr("确定")
    // 取消按钮文本。
    property string rejectText: qsTr("取消")
    // 是否显示取消按钮。
    property bool showReject: true
    // 第三个按钮文本，为空时不显示（位于取消按钮左侧）。
    property string extraText: ""
    // 点击遮罩是否视为取消。
    property bool closeOnBackdrop: true
    // 是否已打开。
    property bool opened: false

    // 用户确认时发出。
    signal accepted()
    // 用户取消时发出。
    signal rejected()
    // 用户点击第三个按钮时发出。
    signal extraClicked()

    // 打开对话框。
    function open() {
        opened = true
    }

    // 关闭对话框。
    function close() {
        opened = false
    }

    anchors.fill: parent
    visible: opened
    z: 2000

    // 半透明遮罩，点击背景视为取消。
    Rectangle {
        anchors.fill: parent
        color: Qt.rgba(0.0, 0.0, 0.0, 0.45)

        MouseArea {
            anchors.fill: parent
            onClicked: {
                if (!dialogBox.closeOnBackdrop)
                    return
                dialogBox.close()
                dialogBox.rejected()
            }
        }
    }

    Card {
        id: dialogCard
        anchors.centerIn: parent
        width: Math.min(400, dialogBox.width - 48)
        padding: 20
        spacing: 12

        Text {
            width: parent.width
            text: dialogBox.title
            elide: Text.ElideRight
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontSubtitle - 4
            font.weight: Font.DemiBold
            color: Theme.text
        }

        Text {
            width: parent.width
            text: dialogBox.text
            visible: dialogBox.text !== ""
            wrapMode: Text.Wrap
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            color: Theme.subtext
        }

        Row {
            width: parent.width
            spacing: 8
            layoutDirection: Qt.RightToLeft

            FlatButton {
                text: dialogBox.acceptText
                accent: true
                onClicked: {
                    dialogBox.close()
                    dialogBox.accepted()
                }
            }

            FlatButton {
                text: dialogBox.rejectText
                visible: dialogBox.showReject
                onClicked: {
                    dialogBox.close()
                    dialogBox.rejected()
                }
            }

            FlatButton {
                text: dialogBox.extraText
                visible: dialogBox.extraText !== ""
                onClicked: {
                    dialogBox.close()
                    dialogBox.extraClicked()
                }
            }
        }
    }
}
