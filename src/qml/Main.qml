// 应用主窗口：无边框 Fluent 窗口，顶部标题栏、左侧导航与右侧页面栈。
import QtCore
import QtQuick
import QtQuick.Layouts
import App

Window {
    id: root

    // 设置键：导航栏折叠状态。
    Settings {
        id: windowSettings
        category: "window"
        property bool navCompact: false
    }

    // 导航项模型：串口监视与 RTCM3 解析。
    readonly property var navItems: [
        { glyph: Icons.table, label: qsTr("串口监视") },
        { glyph: Icons.satellite, label: qsTr("RTCM3 解析") }
    ]

    width: 1000
    height: 650
    minimumWidth: 520
    minimumHeight: 360
    visible: true
    title: qsTr("通讯协议分析仪")
    // Mica 时窗口底色透明，由 DWM 绘制系统背景。
    color: Theme.mica ? "transparent" : Theme.page
    flags: Qt.Window | Qt.WindowMinMaxButtonsHint | Qt.WindowCloseButtonHint

    // 无边框窗口的原生边框、命中测试与深色标题栏。
    WindowFrame {
        id: frame
        window: root
        dark: Theme.dark
        mica: Theme.mica
        maximizeButton: maximizeCaptionButton
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // 标题栏：图标 + 标题 + 窗口按钮。
        TitleBar {
            Layout.fillWidth: true
            title: root.title
            window: root
            frame: frame

            Row {
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom

                CaptionButton {
                    glyph: Icons.minimize
                    onClicked: root.showMinimized()
                    Component.onCompleted: frame.addExclude(this)
                }

                CaptionButton {
                    id: maximizeCaptionButton
                    glyph: root.visibility === Window.Maximized ? Icons.restore : Icons.maximize
                    onClicked: root.visibility === Window.Maximized ? root.showNormal() : root.showMaximized()
                    Component.onCompleted: frame.addExclude(this)
                }

                CaptionButton {
                    glyph: Icons.close
                    closeStyle: true
                    onClicked: root.close()
                    Component.onCompleted: frame.addExclude(this)
                }
            }
        }

        // 主体：左侧导航 + 右侧页面。
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            NavRail {
                id: navRail
                Layout.fillHeight: true
                currentIndex: pageStack.currentIndex
                compact: windowSettings.navCompact
                topModel: root.navItems
                onItemSelected: function(index) { pageStack.currentIndex = index }
                onCompactToggled: windowSettings.navCompact = !windowSettings.navCompact
            }

            // 页面容器。
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    // 连接工具栏：仅串口监视与 RTCM3 解析页面显示。
                    ConnectionBar {
                        Layout.fillWidth: true
                        visible: pageStack.currentIndex === 0 || pageStack.currentIndex === 1
                    }

                    StackLayout {
                        id: pageStack
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: 0

                        MonitorPage {}
                        RtcmPage {}
                        SettingsPage {
                            navCompact: windowSettings.navCompact
                            onNavCompactRequested: function(compact) { windowSettings.navCompact = compact }
                            onNotify: function(kind, title, text) { infoBar.notify(kind, title, text) }
                        }
                        AboutPage {}
                    }
                }

                // 后端提示转发到信息栏。
                Connections {
                    target: Connection
                    function onNotify(kind, title, text) { infoBar.notify(kind, title, text) }
                }

                Connections {
                    target: Traffic
                    function onNotify(kind, title, text) { infoBar.notify(kind, title, text) }
                }

                Connections {
                    target: Transmit
                    function onNotify(kind, title, text) { infoBar.notify(kind, title, text) }
                }

                // 信息栏宿主，浮在页面右上角。
                InfoBar {
                    id: infoBar
                    anchors.right: parent.right
                    anchors.rightMargin: 16
                    z: 1000
                }
            }
        }
    }

    // 更新对话框：新版本确认、下载进度与失败提示，覆盖整个窗口。
    UpdateDialogs {}
}
