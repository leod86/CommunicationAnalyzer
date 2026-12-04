// 设置页：外观相关的用户设置（主题模式、紧凑导航栏）。
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App

Item {
    id: settingsPage

    // 向宿主窗口请求显示信息栏提示。
    signal notify(string kind, string title, string text)

    // 导航栏是否折叠，由 Main.qml 绑定并负责持久化。
    property bool navCompact: false
    // 用户切换紧凑导航栏时发出，参数为新的折叠状态。
    signal navCompactRequested(bool compact)

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 48
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ThinScrollBar {}

        ColumnLayout {
            id: contentColumn
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 24
            spacing: 20

            Text {
                text: qsTr("设置")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontTitle - 6
                font.weight: Font.DemiBold
                color: Theme.text
            }

            // 分组：外观。
            Text {
                text: qsTr("外观")
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontBody
                font.weight: Font.DemiBold
                color: Theme.subtext
            }

            Card {
                Layout.fillWidth: true
                padding: Theme.rowInset

                SettingRow {
                    width: parent.width
                    title: qsTr("主题模式")
                    description: qsTr("选择浅色、深色或跟随系统设置")

                    ChoiceBox {
                        width: 160
                        model: [qsTr("跟随系统"), qsTr("浅色"), qsTr("深色")]
                        currentIndex: SystemTheme.mode
                        onActivated: function(index) {
                            SystemTheme.mode = index
                            settingsPage.notify("success", qsTr("外观"), qsTr("主题模式已更新"))
                        }
                    }
                }

                SettingRow {
                    width: parent.width
                    visible: SystemTheme.micaSupported
                    title: qsTr("Mica 背景")
                    description: qsTr("窗口透出桌面色调（Windows 11）")

                    ToggleSwitch {
                        checked: SystemTheme.micaEnabled
                        onToggled: SystemTheme.micaEnabled = checked
                    }
                }

                SettingRow {
                    width: parent.width
                    title: qsTr("紧凑导航栏")
                    description: qsTr("折叠左侧导航为仅图标模式")

                    ToggleSwitch {
                        checked: settingsPage.navCompact
                        onToggled: {
                            settingsPage.navCompactRequested(checked)
                            // 点击会打断 checked 绑定，恢复为跟随 navCompact，以便导航栏折叠按钮也能同步。
                            checked = Qt.binding(function() { return settingsPage.navCompact })
                            settingsPage.notify("info", qsTr("外观"), checked ? qsTr("导航栏已折叠")
                                                                                  : qsTr("导航栏已展开"))
                        }
                    }
                }
            }
        }
    }
}
