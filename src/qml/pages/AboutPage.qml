// 关于页：仿 Win顺 设置窗口页面。左上 24 像素粗体页标题，其下“通讯协议分析仪”分区卡片，
// 显示当前版本，并可手动检查更新。
import QtQuick
import App

Item {
    id: aboutPage

    // 页标题。
    Text {
        id: pageTitle
        x: 20
        y: 12
        text: qsTr("关于")
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontDisplay
        font.bold: true
        color: Theme.text
    }

    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: pageTitle.bottom
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        anchors.topMargin: 16
        spacing: 20

        SettingsSection {
            width: parent.width
            title: qsTr("通讯协议分析仪")
            glyph: Icons.infoOutline

            SettingRow {
                title: qsTr("当前版本")
                description: qsTr("v%1").arg(Qt.application.version)
            }

            SettingRow {
                title: qsTr("检查更新")
                description: qsTr("程序启动时会自动检查 GitHub 正式版本，确认后下载、安装并自动重启；也可以随时手动检查。")

                FlatButton {
                    text: Updater.checking ? qsTr("正在检查…") : qsTr("检查更新")
                    enabled: !Updater.checking
                    onClicked: Updater.checkManually()
                }
            }
        }
    }
}
