// 多字符串发送面板：50 条预设按面板宽度排成多列网格（每列至少 340 宽，行高 40）。每条为 75x32 类型选择、
// 带清除按钮的内容输入与 52x32 发送开关；透明底，与窗口背景一致。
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

    GridView {
        id: quickGrid

        // 列数：按每列至少 340 宽计算。
        readonly property int columns: Math.max(1, Math.floor(width / 340))

        anchors.fill: parent
        anchors.topMargin: 2
        clip: true
        cellWidth: Math.floor(width / columns)
        cellHeight: 40
        // 模型只提供行数；行创建时向 Transmit.quickItem() 读取最新内容，
        // 用户修改只写回后端，不触发模型重建，避免正在编辑的行失去焦点。
        model: Transmit.quickItems.length
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ThinScrollBar {}

        delegate: Row {
            id: quickRow
            required property int index

            // 当前行的发送类型：0 文本，1 HEX。
            property int mode: 0

            // 列间留 12，最右列让出滚动条位置。
            width: quickGrid.cellWidth - 12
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
                height: Theme.controlHeight
                font.pixelSize: Theme.fontCompact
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
                height: Theme.controlHeight
                font.pixelSize: Theme.fontCompact
                clearButtonEnabled: true
                placeholderText: qsTr("字符串 %1").arg(quickRow.index + 1)
                validator: quickRow.mode === 1 ? hexValidator : null
                // 只响应用户输入，程序回填不写回后端。
                onTextEdited: Transmit.setQuickItem(quickRow.index, quickRow.mode, text)
            }

            ToggleButton {
                id: sendQuickButton
                width: 52
                height: Theme.controlHeight
                font.pixelSize: Theme.fontCompact
                text: qsTr("发送")
                enabled: Connection.connected && quickRow.contentValid
                onClicked: {
                    // 发送的内容同样记入单条发送的历史（按行的类型分文本与 HEX）。
                    SendHistory.remember(quickRow.mode === 1 ? "hex" : "text", contentField.text)
                    Transmit.sendQuick(quickRow.index)
                }
            }
        }
    }

    // HEX 模式下的输入限制。
    RegularExpressionValidator {
        id: hexValidator
        regularExpression: /^[0-9A-Fa-f\s]*$/
    }
}
