// 关于页：应用名称、版本号与简介。
import QtQuick
import QtQuick.Layouts
import App

Item {
    id: aboutPage

    ColumnLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 24
        spacing: 16

        Text {
            text: qsTr("关于")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontTitle - 6
            font.weight: Font.DemiBold
            color: Theme.text
        }

        Card {
            Layout.fillWidth: true
            spacing: 8

            Row {
                spacing: 14

                Text {
                    text: Icons.table
                    font.family: SystemTheme.iconFont
                    font.pixelSize: 28
                    color: Theme.accent
                    anchors.verticalCenter: parent.verticalCenter
                }

                Column {
                    spacing: 4

                    Text {
                        text: qsTr("通讯协议分析仪")
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontSubtitle
                        font.weight: Font.DemiBold
                        color: Theme.text
                    }

                    Text {
                        text: qsTr("版本 %1").arg(Qt.application.version)
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.fontBody
                        color: Theme.subtext
                    }
                }
            }

            Text {
                width: parent.width
                text: qsTr("串口/BLE 通讯监视与 RTCM3 解析工具")
                wrapMode: Text.Wrap
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                color: Theme.subtext
            }
        }
    }
}
