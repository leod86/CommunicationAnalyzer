// 标题栏：显示应用图标与标题，右侧嵌入窗口按钮，空白区域可拖动窗口。
import QtQuick
import App

Item {
    id: titleBar

    // 窗口标题。
    property string title: ""
    // 应用图标码点。
    property string iconGlyph: Icons.table
    // 窗口对象，用于拖动与双击最大化。
    property var window: null
    // 窗口框架对象，用于登记拖动区域。
    property var frame: null

    implicitHeight: Theme.titleBarHeight

    // 应用图标。
    Text {
        id: iconLabel
        anchors.left: parent.left
        anchors.leftMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        text: titleBar.iconGlyph
        font.family: SystemTheme.iconFont
        font.pixelSize: 14
        color: Theme.accent
    }

    // 窗口标题。
    Text {
        anchors.left: iconLabel.right
        anchors.leftMargin: 8
        anchors.right: parent.right
        anchors.rightMargin: Theme.captionButtonWidth * 3 + 8
        anchors.verticalCenter: parent.verticalCenter
        text: titleBar.title
        elide: Text.ElideRight
        font.family: Theme.fontFamily
        font.pixelSize: Theme.fontCaption
        color: Theme.text
    }

    // 拖动区域：标题栏空白处按下时交给原生命中测试拖动窗口。
    MouseArea {
        id: titleLabelSpacer
        anchors.left: iconLabel.right
        anchors.leftMargin: 8
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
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
}
