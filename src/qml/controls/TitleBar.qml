// 标题栏：仿 ElaAppBar，高 45，按钮 40x30 顶部对齐。左侧为后退、前进、导航栏开关与标题，
// 右侧为置顶、主题切换、最小化、最大化、关闭；空白区域可拖动窗口，双击最大化/还原。
import QtQuick
import App

Item {
    id: titleBar

    // 窗口标题。
    property string title: ""
    // 窗口对象，用于最小化、最大化与关闭。
    property var window: null
    // 窗口框架对象，用于登记拖动与交互区域。
    property var frame: null
    // 是否可后退 / 前进。
    property bool canGoBack: false
    property bool canGoForward: false
    // 是否显示导航栏开关按钮。
    property bool navigationButtonVisible: true
    // 是否置顶。
    property bool stayTop: false

    // 最大化按钮，供 WindowFrame 做 Snap Layouts 命中测试。
    readonly property alias maximizeButton: maximizeButton

    // 按钮点击信号。
    signal backClicked()
    signal forwardClicked()
    signal navigationClicked()
    signal stayTopClicked()

    implicitHeight: Theme.titleBarHeight

    // 拖动区域：标题栏空白处按下时交给原生命中测试拖动窗口。
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        onDoubleClicked: {
            if (titleBar.window)
                titleBar.window.visibility === Window.Maximized ? titleBar.window.showNormal()
                                                               : titleBar.window.showMaximized()
        }
        Component.onCompleted: {
            if (titleBar.frame)
                titleBar.frame.addHandle(titleBar)
        }
    }

    Row {
        id: leftButtons
        anchors.left: parent.left
        anchors.top: parent.top

        CaptionButton {
            width: 35
            glyph: Icons.arrowLeft
            enabled: titleBar.canGoBack
            onClicked: titleBar.backClicked()
            Component.onCompleted: titleBar.frame.addExclude(this)
        }

        CaptionButton {
            width: 35
            glyph: Icons.arrowRight
            enabled: titleBar.canGoForward
            onClicked: titleBar.forwardClicked()
            Component.onCompleted: titleBar.frame.addExclude(this)
        }

        CaptionButton {
            glyph: Icons.menu
            visible: titleBar.navigationButtonVisible
            onClicked: titleBar.navigationClicked()
            Component.onCompleted: titleBar.frame.addExclude(this)
        }
    }

    // 窗口标题（左边距 10，与按钮同高居中）。
    Text {
        anchors.left: leftButtons.right
        anchors.leftMargin: 10
        anchors.right: rightButtons.left
        anchors.rightMargin: 8
        y: (Theme.captionButtonHeight - height) / 2
        text: titleBar.title
        elide: Text.ElideRight
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontBody
        color: Theme.basicText
    }

    Row {
        id: rightButtons
        anchors.right: parent.right
        anchors.top: parent.top

        CaptionButton {
            id: stayTopButton
            glyph: Icons.pin
            glyphRotation: titleBar.stayTop ? 0 : 45
            active: titleBar.stayTop
            onClicked: titleBar.stayTopClicked()
            Component.onCompleted: titleBar.frame.addExclude(this)
        }

        CaptionButton {
            glyph: Theme.dark ? Icons.sunBright : Icons.moonStars
            onClicked: SystemTheme.toggleTheme()
            Component.onCompleted: titleBar.frame.addExclude(this)
        }

        CaptionButton {
            glyph: Icons.minimize
            onClicked: titleBar.window.showMinimized()
            Component.onCompleted: titleBar.frame.addExclude(this)
        }

        CaptionButton {
            id: maximizeButton
            glyph: titleBar.window && titleBar.window.visibility === Window.Maximized ? Icons.restore : Icons.maximize
            glyphSize: 13
            onClicked: titleBar.window.visibility === Window.Maximized ? titleBar.window.showNormal()
                                                                       : titleBar.window.showMaximized()
            Component.onCompleted: titleBar.frame.addExclude(this)
        }

        CaptionButton {
            glyph: Icons.close
            glyphSize: 18
            closeStyle: true
            onClicked: titleBar.window.close()
            Component.onCompleted: titleBar.frame.addExclude(this)
        }
    }

    HoverTip {
        target: stayTopButton
        text: titleBar.stayTop ? qsTr("取消置顶") : qsTr("窗口置顶")
    }
}
