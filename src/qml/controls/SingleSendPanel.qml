// 单条发送面板：横向布局，适合放在收发记录下方。第一行为 ABC/HEX 模式按钮、当前模式的输入框（带清除按钮，记忆发送过的内容并按输入匹配弹出）
// 与发送按钮（点击后亮起 300ms）；第二行为校验、结束符、连续发送开关与间隔输入，窄时自动换行。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import App

Item {
    id: sendPanel

    // 标签与控件字号。
    readonly property int labelSize: Theme.fontBody
    // 控件高度。
    readonly property int rowHeight: Theme.controlHeight

    // 内容所需高度（随第二行换行变化），供宿主限制面板最小高度。
    implicitHeight: sendColumn.implicitHeight + 2

    // 后台内容变化（如 HEX 与文本互转）时回填输入框，避免绑定被打断后不同步。
    Connections {
        target: Transmit

        function onTextInputChanged() {
            if (textField.text !== Transmit.textInput)
                textField.text = Transmit.textInput
        }

        function onHexInputChanged() {
            if (hexField.text !== Transmit.hexInput)
                hexField.text = Transmit.hexInput
        }

        function onIntervalChanged() {
            if (intervalField.text !== String(Transmit.interval))
                intervalField.text = String(Transmit.interval)
        }
    }

    /*****************************************************
    函数名称：sendCurrent()
    入口参数：无
    出口参数：无
    函数功能：发送当前输入，可发送时把输入内容记入当前模式的历史
    *****************************************************/
    function sendCurrent() {
        if (!Transmit.canSend)
            return
        const field = Transmit.hexMode ? hexField : textField
        field.remember(field.text)
        Transmit.send()
    }

    // 行内小标签：与控件同高、文字垂直居中。
    component FieldLabel: Text {
        height: sendPanel.rowHeight
        verticalAlignment: Text.AlignVCenter
        font.family: Theme.fontFamily
        font.pixelSize: sendPanel.labelSize
        color: Theme.basicText
    }

    ColumnLayout {
        id: sendColumn
        anchors.fill: parent
        anchors.topMargin: 2
        spacing: 10

        // 第一行：模式切换、输入框与发送按钮。
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            // 发送类型切换。
            FlatButton {
                id: modeButton
                Layout.preferredWidth: 64
                Layout.preferredHeight: sendPanel.rowHeight
                font.pixelSize: sendPanel.labelSize
                text: Transmit.hexMode ? qsTr("HEX") : qsTr("ABC")
                onClicked: Transmit.hexMode = !Transmit.hexMode

                HoverTip {
                    target: modeButton
                    text: Transmit.hexMode ? qsTr("当前发送类型为HEX，点击切换为文本")
                                           : qsTr("当前发送类型为文本，点击切换为HEX")
                }
            }

            // 文本发送输入，文本模式下显示。
            HistoryInputBox {
                id: textField
                historyKey: "text"
                visible: !Transmit.hexMode
                Layout.fillWidth: true
                Layout.preferredHeight: sendPanel.rowHeight
                font.pixelSize: sendPanel.labelSize
                clearButtonEnabled: true
                placeholderText: qsTr("输入文本数据，例如：Spd_Cmd:0.0，回车发送")
                text: Transmit.textInput
                onTextChanged: {
                    if (Transmit.textInput !== text)
                        Transmit.textInput = text
                }
                onAccepted: sendPanel.sendCurrent()
            }

            // HEX 发送输入，HEX 模式下显示，只允许十六进制字符与空白。
            HistoryInputBox {
                id: hexField
                historyKey: "hex"
                visible: Transmit.hexMode
                Layout.fillWidth: true
                Layout.preferredHeight: sendPanel.rowHeight
                font.pixelSize: sendPanel.labelSize
                clearButtonEnabled: true
                placeholderText: qsTr("输入HEX数据，例如：01 03 00 00 00 02，回车发送")
                text: Transmit.hexInput
                validator: RegularExpressionValidator {
                    regularExpression: /^[0-9A-Fa-f\s]*$/
                }
                onTextChanged: {
                    if (Transmit.hexInput !== text)
                        Transmit.hexInput = text
                }
                onAccepted: sendPanel.sendCurrent()
            }

            // 发送按钮，未连接或输入非法时禁用。
            ToggleButton {
                id: sendButton
                Layout.preferredWidth: 80
                Layout.preferredHeight: sendPanel.rowHeight
                font.pixelSize: sendPanel.labelSize
                text: qsTr("发送")
                enabled: Transmit.canSend
                onClicked: {
                    toggled = true
                    sendFlash.restart()
                    sendPanel.sendCurrent()
                }

                // 发送后按钮亮起 300ms。
                Timer {
                    id: sendFlash
                    interval: 300
                    onTriggered: sendButton.toggled = false
                }
            }
        }

        // 第二行：校验、结束符、连续发送与间隔，按宽度自动换行（面板在右侧时较窄）。
        Flow {
            Layout.fillWidth: true
            // 高度不足时也不压缩，避免换行后的控件与上一行重叠。
            Layout.minimumHeight: implicitHeight
            spacing: 12

            // 校验算法选择。
            Row {
                spacing: 8

                FieldLabel { text: qsTr("校验") }

                ChoiceBox {
                    id: checksumBox
                    width: 150
                    height: sendPanel.rowHeight
                    font.pixelSize: sendPanel.labelSize
                    model: Transmit.checksumOptions
                    textRole: "text"
                    valueRole: "value"
                    currentIndex: count > 0 ? indexOfValue(Transmit.checksum) : -1
                    onActivated: Transmit.checksum = currentValue

                    HoverTip {
                        target: checksumBox
                        text: qsTr("发送前追加校验值")
                    }
                }
            }

            // 结束符选择。
            Row {
                spacing: 8

                FieldLabel { text: qsTr("结束符") }

                ChoiceBox {
                    id: suffixBox
                    width: 110
                    height: sendPanel.rowHeight
                    font.pixelSize: sendPanel.labelSize
                    model: Transmit.suffixOptions
                    textRole: "text"
                    valueRole: "value"
                    currentIndex: count > 0 ? indexOfValue(Transmit.suffix) : -1
                    onActivated: Transmit.suffix = currentValue

                    HoverTip {
                        target: suffixBox
                        text: qsTr("发送结束符")
                    }
                }
            }

            // 连续发送开关与间隔。
            Row {
                spacing: 8

                ToggleButton {
                    width: 88
                    height: sendPanel.rowHeight
                    font.pixelSize: sendPanel.labelSize
                    text: qsTr("连续发送")
                    toggled: Transmit.continuous
                    enabled: Connection.connected
                    onClicked: Transmit.setContinuous(!Transmit.continuous)
                }

                FieldLabel { text: qsTr("间隔(ms)") }

                InputBox {
                    id: intervalField
                    width: 72
                    height: sendPanel.rowHeight
                    horizontalAlignment: TextInput.AlignHCenter
                    leftPadding: 4
                    rightPadding: 4
                    font.pixelSize: sendPanel.labelSize
                    text: String(Transmit.interval)
                    validator: IntValidator {
                        bottom: 10
                        top: 600000
                    }
                    onEditingFinished: Transmit.interval = parseInt(text, 10)

                    HoverTip {
                        target: intervalField
                        text: qsTr("连续发送间隔，范围10～600000毫秒")
                    }
                }
            }
        }

        // 剩余空间留白，保持控件靠上排列。
        Item {
            Layout.fillHeight: true
        }
    }
}
