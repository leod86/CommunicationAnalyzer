// 更新对话框组：新版本确认、下载进度与更新失败提示，状态全部来自 Updater 单例。
import QtQuick
import App

Item {
    id: updateDialogs

    anchors.fill: parent
    z: 2000

    // 后端状态变化时打开或关闭对应对话框；打开/关闭不用绑定，避免按钮点击后绑定被打断。
    Connections {
        target: Updater

        function onConfirmChanged() {
            if (Updater.confirmVisible)
                confirmDialog.open()
            else
                confirmDialog.close()
        }

        function onErrorOccurred(title, text) {
            errorDialog.title = title
            errorDialog.text = text
            errorDialog.open()
        }
    }

    // 新版本确认：立即更新 / 跳过此版本 / 稍后提醒（点遮罩视为稍后提醒）。
    DialogBox {
        id: confirmDialog
        title: qsTr("发现新版本")
        text: Updater.confirmText
        acceptText: qsTr("立即更新")
        rejectText: qsTr("稍后提醒")
        extraText: qsTr("跳过此版本")
        onAccepted: Updater.acceptUpdate()
        onRejected: Updater.remindLater()
        onExtraClicked: Updater.skipVersion()
    }

    // 下载进度：遮罩不响应点击，只能通过"取消下载"中止。
    Item {
        id: progressDialog
        anchors.fill: parent
        visible: Updater.progressVisible

        Rectangle {
            anchors.fill: parent
            color: Qt.rgba(0.0, 0.0, 0.0, 0.45)

            // 吞掉遮罩上的点击，避免操作到下方页面。
            MouseArea {
                anchors.fill: parent
            }
        }

        Card {
            anchors.centerIn: parent
            width: Math.min(400, progressDialog.width - 48)
            padding: 20
            spacing: 12

            Text {
                width: parent.width
                text: qsTr("正在下载更新")
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontSubtitle - 4
                font.weight: Font.DemiBold
                color: Theme.text
            }

            Text {
                width: parent.width
                text: Updater.progressText
                wrapMode: Text.Wrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: Theme.subtext
            }

            // 进度条：进度未知时显示来回移动的滑块。
            Rectangle {
                id: progressTrack
                width: parent.width
                height: 4
                radius: 2
                color: Theme.controlBorder
                clip: true

                Rectangle {
                    id: progressBar
                    height: parent.height
                    radius: 2
                    color: Theme.accentFill
                    width: Updater.progressValue >= 0
                           ? progressTrack.width * Math.min(100, Updater.progressValue) / 100
                           : progressTrack.width * 0.3
                    x: Updater.progressValue >= 0 ? 0 : indeterminateX

                    property real indeterminateX

                    NumberAnimation on indeterminateX {
                        running: progressDialog.visible && Updater.progressValue < 0
                        loops: Animation.Infinite
                        from: -progressTrack.width * 0.3
                        to: progressTrack.width
                        duration: 1200
                    }
                }
            }

            Row {
                width: parent.width
                layoutDirection: Qt.RightToLeft

                FlatButton {
                    text: qsTr("取消下载")
                    onClicked: Updater.cancelDownload()
                }
            }
        }
    }

    // 更新失败提示，只有一个确定按钮。
    DialogBox {
        id: errorDialog
        showReject: false
    }
}
