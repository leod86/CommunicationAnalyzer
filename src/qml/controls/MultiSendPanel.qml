// 多字符串发送面板：50 行预设，每行可选文本/HEX、填写内容并单独发送。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import App

Item {
    id: multiPanel

    // 每行发送类型候选值。
    readonly property var modeOptions: [
        { text: "ABC", value: 0 },
        { text: "HEX", value: 1 }
    ]

    ListView {
        anchors.fill: parent
        clip: true
        // 模型只提供行数；行创建时向 Transmit.quickItem() 读取最新内容，
        // 用户修改只写回后端，不触发模型重建，避免正在编辑的行失去焦点。
        model: Transmit.quickItems.length
        spacing: 7
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ThinScrollBar {}

        delegate: Row {
            id: quickRow
            required property int index

            // 当前行的发送类型：0 文本，1 HEX。
            property int mode: 0

            width: multiPanel.width
            spacing: 5

            // 内容是否可以作为发送数据：非空，HEX 模式还需为完整的十六进制字节。
            readonly property bool contentValid: {
                if (contentField.text.length === 0)
                    return false
                if (quickRow.mode !== 1)
                    return true
                const normalized = contentField.text.replace(/\s+/g, "")
                return normalized.length > 0 && normalized.length % 2 === 0
                        && /^[0-9A-Fa-f]+$/.test(normalized)
            }

            // 行创建时回填后端保存的类型与内容。
            Component.onCompleted: {
                const item = Transmit.quickItem(quickRow.index)
                quickRow.mode = item.mode === 1 ? 1 : 0
                contentField.text = item.content !== undefined ? item.content : ""
            }

            ChoiceBox {
                id: modeBox
                width: 75
                height: 30
                model: multiPanel.modeOptions
                textRole: "text"
                valueRole: "value"
                currentIndex: count > 0 ? indexOfValue(quickRow.mode) : -1
                onActivated: {
                    quickRow.mode = currentValue
                    Transmit.setQuickItem(quickRow.index, quickRow.mode, contentField.text)
                }
            }

            InputBox {
                id: contentField
                width: Math.max(0, quickRow.width - modeBox.width - sendQuickButton.width
                                - quickRow.spacing * 2)
                height: 30
                placeholderText: qsTr("字符串 %1").arg(quickRow.index + 1)
                validator: quickRow.mode === 1 ? hexValidator : null
                // 只响应用户输入，程序回填不写回后端。
                onTextEdited: Transmit.setQuickItem(quickRow.index, quickRow.mode, text)
            }

            FlatButton {
                id: sendQuickButton
                width: 48
                height: 30
                padding: 0
                text: qsTr("发送")
                enabled: Connection.connected && quickRow.contentValid
                onClicked: Transmit.sendQuick(quickRow.index)
            }
        }
    }

    // HEX 模式下的输入限制。
    RegularExpressionValidator {
        id: hexValidator
        regularExpression: /^[0-9A-Fa-f\s]*$/
    }
}
