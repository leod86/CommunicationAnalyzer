// 设置页：仿 Win顺 设置窗口页面。左上 24 像素粗体页标题，其下可滚动的分区列（分区间距 20）；
// “外观”分区卡片内为主题模式、窗口效果、导航栏模式与页面切换动画四行，取值直接读写 SystemTheme。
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
                glyph: Icons.sunBright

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
        }
    }
}
