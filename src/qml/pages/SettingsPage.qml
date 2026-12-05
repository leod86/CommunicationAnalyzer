// 设置页：仿 Win顺 设置窗口页面。左上 24 像素粗体页标题，其下可滚动的分区列（分区间距 20），分区以小字类别名分隔：
// 外观（主题、主题色、窗口效果、导航栏、切换动画，主题色读写 UiSettings，其余读写 SystemTheme）、交互（悬停展开下拉、点击记录折叠面板）、
// 通知（消息提示位置），后两类读写 UiSettings。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import App

Item {
    id: settingsPage

    // 向宿主窗口请求显示信息栏提示（保留接口，设置页本身不弹提示）。
    signal notify(string kind, string title, string text)

    // 页标题。
    Text {
        id: pageTitle
        x: 20
        y: 12
        text: qsTr("设置")
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontDisplay
        font.bold: true
        color: Theme.text
    }

    Flickable {
        id: scrollArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: pageTitle.bottom
        anchors.bottom: parent.bottom
        anchors.topMargin: 16
        contentWidth: width
        contentHeight: contentColumn.implicitHeight + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ThinScrollBar {}

        Column {
            id: contentColumn
            x: 20
            width: scrollArea.width - 40
            spacing: 20

            SettingsSection {
                width: parent.width
                title: qsTr("外观")

                SettingRow {
                    title: qsTr("主题模式")
                    description: qsTr("界面使用浅色或深色")

                    Segmented {
                        labels: [qsTr("浅色"), qsTr("深色")]
                        current: SystemTheme.theme
                        onActivated: function(index) { SystemTheme.theme = index }
                    }
                }

                SettingRow {
                    title: qsTr("跟随系统强调色")
                    description: SystemTheme.systemAccentAvailable ? qsTr("使用 Windows 个性化设置中的强调色")
                                                                   : qsTr("未读取到 Windows 强调色，将使用下方自选颜色")

                    ToggleSwitch {
                        checked: UiSettings.followSystemAccent
                        onToggled: UiSettings.followSystemAccent = checked
                    }
                }

                SettingRow {
                    title: qsTr("主题色")
                    description: Theme.useSystemAccent ? qsTr("关闭“跟随系统强调色”后可自选")
                                                       : qsTr("按钮、选中标记与开关等使用的强调色")

                    // 色块：直径 22 的圆，当前项外加 2 像素主色描边圆环，悬停时放大；跟随系统时淡化且不可选。
                    Row {
                        spacing: 6
                        enabled: !Theme.useSystemAccent
                        opacity: enabled ? 1 : 0.4

                        Repeater {
                            model: Theme.accentPresets

                            Item {
                                id: swatch
                                required property int index
                                required property var modelData
                                readonly property bool active: !Theme.useSystemAccent && UiSettings.accentIndex === swatch.index

                                width: 30
                                height: 30

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 30
                                    height: 30
                                    radius: 15
                                    color: "transparent"
                                    border.width: 2
                                    border.color: swatch.active ? Theme.primaryNormal : "transparent"
                                }

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: swatchMouse.containsMouse && !swatch.active ? 24 : 22
                                    height: width
                                    radius: width / 2
                                    color: Theme.dark ? swatch.modelData.dark : swatch.modelData.light
                                }

                                MouseArea {
                                    id: swatchMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: UiSettings.accentIndex = swatch.index
                                }

                                HoverTip {
                                    target: swatchMouse
                                    text: swatch.modelData.name
                                }
                            }
                        }
                    }
                }

                SettingRow {
                    title: qsTr("窗口效果")
                    description: qsTr("窗口背景材质，Mica 等效果需要 Windows 11")

                    ChoiceBox {
                        width: 150
                        model: ["Normal", "ElaMica", "Mica", "Mica-Alt", "Acrylic", "Dwm-Blur"]
                        currentIndex: SystemTheme.windowDisplayMode
                        onActivated: function(index) { SystemTheme.windowDisplayMode = index }
                    }
                }

                SettingRow {
                    title: qsTr("左侧导航栏")
                    description: qsTr("自动：窗口较窄时只显示图标")

                    Segmented {
                        labels: [qsTr("自动"), qsTr("最小"), qsTr("紧凑"), qsTr("展开")]
                        current: SystemTheme.navigationMode
                        onActivated: function(index) { SystemTheme.navigationMode = index }
                    }
                }

                SettingRow {
                    title: qsTr("页面切换动画")
                    description: qsTr("切换页面时的过渡效果")

                    Segmented {
                        labels: [qsTr("无"), qsTr("弹出"), qsTr("缩放"), qsTr("翻转"), qsTr("模糊")]
                        current: SystemTheme.stackSwitchMode
                        onActivated: function(index) { SystemTheme.stackSwitchMode = index }
                    }
                }
            }

            SettingsSection {
                width: parent.width
                title: qsTr("交互")

                SettingRow {
                    title: qsTr("悬停展开下拉框")
                    description: qsTr("鼠标停留在下拉框上时自动展开，移开后自动收起")

                    ToggleSwitch {
                        checked: UiSettings.hoverOpenDropdown
                        onToggled: UiSettings.hoverOpenDropdown = checked
                    }
                }

                SettingRow {
                    title: qsTr("点击记录区折叠发送区")
                    description: qsTr("在串口监视页点击收发记录时自动折叠下方的功能面板")

                    ToggleSwitch {
                        checked: UiSettings.collapsePanelOnLogClick
                        onToggled: UiSettings.collapsePanelOnLogClick = checked
                    }
                }
            }

            SettingsSection {
                width: parent.width
                title: qsTr("通知")

                SettingRow {
                    title: qsTr("消息提示位置")
                    description: qsTr("连接、更新等提示在窗口中弹出的位置")

                    Segmented {
                        labels: [qsTr("左上"), qsTr("右上"), qsTr("左下"), qsTr("右下")]
                        current: UiSettings.infoBarPosition
                        onActivated: function(index) { UiSettings.infoBarPosition = index }
                    }
                }
            }
        }
    }
}
