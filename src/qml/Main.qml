// 应用主窗口：仿 ElaWindow。顶部标题栏（45）与全宽连接工具栏，其下为左侧导航（x=5）与中央页面区；
// 中央页面区仅左上角圆角 10，BasicBaseLine 描边、WindowCentralStackBase 半透明底。
// 窗口效果、导航栏模式与页面切换动画均取自设置页（SystemTheme）。
import QtCore
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import App

Window {
    id: root

    // 设置键：窗口置顶。
    Settings {
        id: windowSettings
        category: "window"
        property bool alwaysOnTop: false
    }

    // 导航项模型：串口监视与 RTCM3 解析。
    readonly property var navItems: [
        { glyph: Icons.table, label: qsTr("串口监视") },
        { glyph: Icons.satellite, label: qsTr("RTCM3 解析") }
    ]

    // 自动模式下按窗口宽度决定导航栏形态：≥850 展开，550~850 紧凑，<550 最小。
    readonly property int autoNavMode: width >= 850 ? 3 : (width >= 550 ? 2 : 1)
    // 用户点击导航栏开关后临时指定的形态，0 表示未指定。
    property int manualNavMode: 0
    // 当前导航栏形态：1 最小，2 紧凑，3 展开。
    readonly property int navDisplayMode: manualNavMode !== 0 ? manualNavMode
                                                              : (SystemTheme.navigationMode === 0 ? autoNavMode : SystemTheme.navigationMode)

    // 页面访问历史，供标题栏后退/前进使用。
    property var backHistory: []
    property var forwardHistory: []

    // 切换到指定页面；record 为 true 时记入后退历史并清空前进历史。
    function navigateTo(index, record) {
        if (index === pageStack.currentIndex)
            return
        if (record) {
            backHistory = backHistory.concat([pageStack.currentIndex])
            forwardHistory = []
        }
        pageStack.currentIndex = index
        pageSwitch.play()
    }

    // 后退到上一个页面。
    function goBack() {
        if (backHistory.length === 0)
            return
        const target = backHistory[backHistory.length - 1]
        forwardHistory = forwardHistory.concat([pageStack.currentIndex])
        backHistory = backHistory.slice(0, backHistory.length - 1)
        navigateTo(target, false)
    }

    // 前进到下一个页面。
    function goForward() {
        if (forwardHistory.length === 0)
            return
        const target = forwardHistory[forwardHistory.length - 1]
        backHistory = backHistory.concat([pageStack.currentIndex])
        forwardHistory = forwardHistory.slice(0, forwardHistory.length - 1)
        navigateTo(target, false)
    }

    onAutoNavModeChanged: manualNavMode = 0

    Connections {
        target: SystemTheme
        function onNavigationModeChanged() { root.manualNavMode = 0 }
    }

    width: 1000
    height: 650
    minimumWidth: 520
    minimumHeight: 360
    visible: true
    title: qsTr("通讯协议分析仪")
    // Normal 为 WindowBase 实色；其余效果由系统背景或 ElaMica 图片绘制底色。
    color: Theme.transparentWindow ? "transparent" : Theme.windowBase
    flags: Qt.Window | Qt.WindowMinMaxButtonsHint | Qt.WindowCloseButtonHint

    // 无边框窗口的原生边框、命中测试、系统背景与置顶。
    WindowFrame {
        id: frame
        window: root
        dark: Theme.dark
        backdrop: SystemTheme.windowDisplayMode
        topMost: windowSettings.alwaysOnTop
        maximizeButton: titleBar.maximizeButton
    }

    // ElaMica：同 Ela，把底图铺满窗口左上角所在屏幕的可用区域，窗口显示其中对应位置的部分。
    Image {
        readonly property rect area: SystemTheme.micaScreenGeometry(root.x, root.y)
        visible: SystemTheme.windowDisplayMode === 1
        source: Theme.dark ? "qrc:/qt/qml/App/assets/MicaDark.png" : "qrc:/qt/qml/App/assets/MicaLight.png"
        x: area.x - root.x
        y: area.y - root.y
        width: area.width
        height: area.height
        fillMode: Image.Stretch
        smooth: true
    }

    // 标题栏。
    TitleBar {
        id: titleBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        title: root.title
        window: root
        frame: frame
        canGoBack: root.backHistory.length > 0
        canGoForward: root.forwardHistory.length > 0
        stayTop: windowSettings.alwaysOnTop
        onBackClicked: root.goBack()
        onForwardClicked: root.goForward()
        onStayTopClicked: windowSettings.alwaysOnTop = !windowSettings.alwaysOnTop
        onNavigationClicked: {
            if (root.navDisplayMode === 1)
                floatingNav.open()
            else
                root.manualNavMode = root.navDisplayMode === 3 ? 2 : 3
        }
    }

    // 主体：左侧导航 + 中央页面区。
    Item {
        id: body
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleBar.bottom
        anchors.bottom: parent.bottom

        NavRail {
            id: navRail
            x: 0
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: implicitWidth
            currentIndex: pageStack.currentIndex
            displayMode: root.navDisplayMode
            topModel: root.navItems
            onItemSelected: function(index) { root.navigateTo(index, true) }
        }

        // 中央页面区：同 Win顺，页面直接铺在窗口背景上，不画外框。
        Item {
            id: centralArea
            anchors.left: navRail.right
            // 导航栏自带左右内缩 12，页面区紧接导航栏；最小模式导航栏隐藏时页面区从左缘开始。
            anchors.leftMargin: navRail.width > 0 ? 0 : 8
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            clip: true

            // 连接工具栏：位于页面区顶部，与页面内容左对齐，仅串口监视与 RTCM3 解析页面显示。
            ConnectionBar {
                id: connectionBar
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                // 与页面内容（边距 12）左对齐。
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.topMargin: visible ? 10 : 0
                visible: pageStack.currentIndex <= 1
                height: visible ? implicitHeight : 0
            }

            Item {
                id: pageHost
                // 页面排在连接工具栏下方。
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: connectionBar.bottom
                anchors.bottom: parent.bottom
                transformOrigin: Item.Center

                transform: [
                    Translate { id: pageShift },
                    Rotation {
                        id: pageFlip
                        origin.x: pageHost.width / 2
                        origin.y: pageHost.height / 2
                        axis { x: 0; y: 1; z: 0 }
                    }
                ]

                StackLayout {
                    id: pageStack
                    anchors.fill: parent
                    currentIndex: 0

                    MonitorPage {}
                    RtcmPage {}
                    SettingsPage {
                        onNotify: function(kind, title, text) { infoBar.notify(kind, title, text) }
                    }
                    AboutPage {}
                }
            }

            // 页面切换动画：0 无，1 弹出，2 缩放，3 翻转，4 模糊（以淡入近似）。
            ParallelAnimation {
                id: pageSwitch

                function play() {
                    stop()
                    const mode = SystemTheme.stackSwitchMode
                    popupShift.to = 0
                    popupShift.from = mode === 1 ? 80 : 0
                    scaleIn.from = mode === 2 ? 0.85 : 1.0
                    flipIn.from = mode === 3 ? 90 : 0
                    fadeIn.from = mode === 0 ? 1.0 : 0.0
                    fadeIn.duration = mode === 4 ? 350 : 300
                    start()
                }

                NumberAnimation {
                    id: popupShift
                    target: pageShift
                    property: "y"
                    duration: 300
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    id: scaleIn
                    target: pageHost
                    property: "scale"
                    to: 1.0
                    duration: 300
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    id: flipIn
                    target: pageFlip
                    property: "angle"
                    to: 0
                    duration: 300
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    id: fadeIn
                    target: pageHost
                    property: "opacity"
                    to: 1.0
                    easing.type: Easing.InOutSine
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

            // 手动检查更新的结果提示。
            Connections {
                target: Updater
                function onNotice(kind, title, text) { infoBar.notify(kind, title, text) }
            }

            // 信息栏宿主，覆盖页面区，停靠位置取自设置（默认左上）。
            InfoBar {
                id: infoBar
                anchors.fill: parent
                position: UiSettings.infoBarPosition
                z: 1000
            }
        }
    }

    // 最小模式下点击导航栏开关弹出的悬浮展开导航。
    T.Popup {
        id: floatingNav
        x: 0
        y: titleBar.height
        width: Theme.navWidth
        height: root.height - titleBar.height
        modal: false
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
        padding: 0

        enter: Transition {
            NumberAnimation { property: "x"; from: -floatingNav.width; to: 0; duration: Theme.animMove; easing.type: Easing.OutCubic }
        }
        exit: Transition {
            NumberAnimation { property: "x"; to: -floatingNav.width; duration: Theme.animMove; easing.type: Easing.OutCubic }
        }

        background: Rectangle {
            color: Theme.popupBase
            border.width: 1
            border.color: Theme.popupBorder
            radius: 8
        }

        contentItem: Item {
            NavRail {
                x: 0
                anchors.top: parent.top
                anchors.topMargin: 0
                anchors.bottom: parent.bottom
                width: Theme.navWidth
                displayMode: 3
                currentIndex: pageStack.currentIndex
                topModel: root.navItems
                onItemSelected: function(index) {
                    root.navigateTo(index, true)
                    floatingNav.close()
                }
            }
        }
    }

    // 更新对话框：新版本确认、下载进度与失败提示，覆盖整个窗口。
    UpdateDialogs {}
}
