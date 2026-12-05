// 带历史记录的输入框：外观同 InputBox。历史来自共用的 SendHistory（按 historyKey 区分文本与 HEX，
// 多字符串发送的内容也记在其中）；输入时按字符（不区分大小写）匹配历史，在下方弹出匹配条目，
// 匹配部分加粗，每条右侧有删除按钮。上下键选择、回车填入、Esc 收起；未选中条目时回车照常触发 accepted。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import App

InputBox {
    id: control

    // 历史记录在设置中的键名（文本与 HEX 分开保存）。
    property string historyKey: "text"
    // 历史条目，最近的在前。
    readonly property var historyItems: historyKey === "hex" ? SendHistory.hexItems : SendHistory.textItems
    // 用户输入后才弹出匹配列表，程序回填或选中条目后不弹出。
    property bool suggesting: false

    // 与当前输入匹配的历史条目（不含与输入完全相同的条目），最多显示 8 条。
    readonly property var matches: {
        const query = control.text.toLowerCase()
        if (query === "")
            return []
        return control.historyItems.filter(item => item !== control.text && item.toLowerCase().indexOf(query) >= 0)
    }

    /*****************************************************
    函数名称：remember(value)
    入口参数：value为要记录的内容
    出口参数：无
    函数功能：把内容记入当前类别的历史并收起匹配列表
    *****************************************************/
    function remember(value) {
        SendHistory.remember(control.historyKey, value)
        control.suggesting = false
    }

    /*****************************************************
    函数名称：pick(value)
    入口参数：value为选中的历史条目
    出口参数：无
    函数功能：把历史条目填入输入框并收起匹配列表
    *****************************************************/
    function pick(value) {
        // 不发 textEdited，避免选中后又弹出匹配列表；内容同步由调用方的 onTextChanged 完成。
        control.suggesting = false
        control.text = value
        control.cursorPosition = value.length
    }

    /*****************************************************
    函数名称：highlighted(value)
    入口参数：value为历史条目
    出口参数：匹配部分加粗的富文本
    函数功能：转义 HTML 后把与输入匹配的第一处加粗
    *****************************************************/
    function highlighted(value) {
        const escape = s => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/ /g, "&nbsp;")
        const at = value.toLowerCase().indexOf(control.text.toLowerCase())
        if (at < 0 || control.text === "")
            return escape(value)
        return escape(value.slice(0, at)) + "<b>" + escape(value.slice(at, at + control.text.length)) + "</b>"
                + escape(value.slice(at + control.text.length))
    }

    // 是否应显示匹配列表；用 open()/close() 控制弹出层，避免外部点击收起后绑定失效。
    readonly property bool suggestionWanted: suggesting && matches.length > 0
    onSuggestionWantedChanged: suggestionWanted ? suggestionPopup.open() : suggestionPopup.close()

    onTextEdited: suggesting = activeFocus
    onActiveFocusChanged: if (!activeFocus) suggesting = false

    // 弹出列表打开时，上下键选择条目、回车填入、Esc 收起；其余按键交给输入框。
    Keys.onPressed: function(event) {
        if (!suggestionPopup.visible)
            return
        if (event.key === Qt.Key_Down) {
            suggestionList.currentIndex = Math.min(suggestionList.count - 1, suggestionList.currentIndex + 1)
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            suggestionList.currentIndex = Math.max(-1, suggestionList.currentIndex - 1)
            event.accepted = true
        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && suggestionList.currentIndex >= 0) {
            control.pick(control.matches[suggestionList.currentIndex])
            event.accepted = true
        } else if (event.key === Qt.Key_Escape) {
            control.suggesting = false
            event.accepted = true
        }
    }

    T.Popup {
        id: suggestionPopup

        y: control.height + 4
        width: control.width
        height: Math.min(suggestionList.contentHeight, 8 * 32) + topPadding + bottomPadding
        padding: 4
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        onClosed: control.suggesting = false

        background: Rectangle {
            radius: Theme.radiusMenu
            color: Theme.popupBase
            border.width: 1
            border.color: Theme.popupBorder
        }

        contentItem: ListView {
            id: suggestionList
            clip: true
            model: control.matches
            currentIndex: -1
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ThinScrollBar {}

            // 匹配结果变化时取消选中。
            onModelChanged: currentIndex = -1

            delegate: Rectangle {
                id: entry
                required property int index
                required property string modelData

                width: ListView.view.width
                height: 32
                radius: Theme.controlRadius
                color: entry.index === suggestionList.currentIndex ? Theme.accentTint
                                                                    : (entryMouse.containsMouse ? Theme.hoverFill : "transparent")

                MouseArea {
                    id: entryMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: control.pick(entry.modelData)
                }

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.right: removeButton.left
                    anchors.rightMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    textFormat: Text.StyledText
                    text: control.highlighted(entry.modelData)
                    font.family: Theme.fontFamily
                    font.pixelSize: control.font.pixelSize
                    color: Theme.text
                    elide: Text.ElideRight
                }

                // 删除按钮：悬停时出现圆角底色。
                Rectangle {
                    id: removeButton
                    anchors.right: parent.right
                    anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    width: 24
                    height: 24
                    radius: Theme.controlRadius
                    color: removeMouse.pressed ? Theme.pressFill : (removeMouse.containsMouse ? Theme.hoverFill : "transparent")

                    Text {
                        anchors.centerIn: parent
                        text: Icons.close
                        font.family: SystemTheme.iconFont
                        font.pixelSize: 10
                        color: removeMouse.containsMouse ? Theme.text : Theme.subtext
                    }

                    MouseArea {
                        id: removeMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: SendHistory.forget(control.historyKey, entry.modelData)
                    }

                    HoverTip {
                        target: removeMouse
                        text: qsTr("删除这条记录")
                    }
                }
            }
        }
    }
}
