// 单条发送面板：文本/HEX 输入、校验与结束符选择、发送模式切换、连续发送与发送按钮。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import App

Item {
    id: sendPanel

    // 左侧小标签字号，与旧面板保持一致。
    readonly property int labelSize: 11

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

    ColumnLayout {
        anchors.fill: parent
        spacing: 7

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 7
            rowSpacing: 7

            // 文本发送输入。
            Text {
                text: qsTr("文本")
                font.family: Theme.fontFamily
                font.pixelSize: sendPanel.labelSize
                color: Theme.subtext
                Layout.alignment: Qt.AlignVCenter
            }

            InputBox {
                id: textField
                Layout.fillWidth: true
                Layout.preferredHeight: 30
                placeholderText: qsTr("输入文本数据，例如：Spd_Cmd:0.0")
                text: Transmit.textInput
                onTextChanged: {
                    if (Transmit.textInput !== text)
                        Transmit.textInput = text
                }
                onAccepted: Transmit.send()
            }

            // HEX 发送输入，只允许十六进制字符与空白。
            Text {
                text: qsTr("HEX")
                font.family: Theme.fontFamily
                font.pixelSize: sendPanel.labelSize
                color: Theme.subtext
                Layout.alignment: Qt.AlignVCenter
            }

            InputBox {
                id: hexField
                Layout.fillWidth: true
                Layout.preferredHeight: 30
                placeholderText: qsTr("输入HEX数据，例如：01 03 00 00 00 02")
                text: Transmit.hexInput
                validator: RegularExpressionValidator {
                    regularExpression: /^[0-9A-Fa-f\s]*$/
                }
                onTextChanged: {
                    if (Transmit.hexInput !== text)
                        Transmit.hexInput = text
                }
                onAccepted: Transmit.send()
            }

            // 校验算法选择。
            Text {
                text: qsTr("校验")
                font.family: Theme.fontFamily
                font.pixelSize: sendPanel.labelSize
                color: Theme.subtext
                Layout.alignment: Qt.AlignVCenter
            }

            ChoiceBox {
                id: checksumBox
                Layout.fillWidth: true
                Layout.preferredHeight: 30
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

            // 结束符选择。
            Text {
                text: qsTr("结束符")
                font.family: Theme.fontFamily
                font.pixelSize: sendPanel.labelSize
                color: Theme.subtext
                Layout.alignment: Qt.AlignVCenter
            }

            ChoiceBox {
                id: suffixBox
                Layout.fillWidth: true
                Layout.preferredHeight: 30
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

            // 发送类型切换。
            Text {
                text: qsTr("模式")
                font.family: Theme.fontFamily
                font.pixelSize: sendPanel.labelSize
                color: Theme.subtext
                Layout.alignment: Qt.AlignVCenter
            }

            FlatButton {
                id: modeButton
                Layout.preferredWidth: 65
                Layout.preferredHeight: 30
                Layout.alignment: Qt.AlignLeft
                text: Transmit.hexMode ? qsTr("HEX") : qsTr("ABC")
                onClicked: Transmit.hexMode = !Transmit.hexMode

                HoverTip {
                    target: modeButton
                    text: Transmit.hexMode ? qsTr("当前发送类型为HEX，点击切换为文本")
                                           : qsTr("当前发送类型为文本，点击切换为HEX")
                }
            }

            // 连续发送开关，与输入框左对齐。
            Item { Layout.preferredWidth: 1; Layout.preferredHeight: 1 }

            ToolToggle {
                Layout.preferredWidth: 88
                Layout.alignment: Qt.AlignLeft
                glyph: Transmit.continuous ? Icons.pause : Icons.play
                text: qsTr("连续发送")
                tip: qsTr("按间隔重复发送当前输入内容")
                checked: Transmit.continuous
                enabled: Connection.connected
                onClicked: Transmit.setContinuous(!Transmit.continuous)
            }

            // 连续发送间隔。
            Text {
                text: qsTr("间隔(ms)")
                font.family: Theme.fontFamily
                font.pixelSize: sendPanel.labelSize
                color: Theme.subtext
                Layout.alignment: Qt.AlignVCenter
            }

            InputBox {
                id: intervalField
                Layout.preferredWidth: 61
                Layout.preferredHeight: 30
                Layout.alignment: Qt.AlignLeft
                horizontalAlignment: TextInput.AlignHCenter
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

            // 发送按钮，未连接或输入非法时禁用。
            Item { Layout.preferredWidth: 1; Layout.preferredHeight: 1 }

            FlatButton {
                Layout.preferredWidth: 65
                Layout.preferredHeight: 30
                Layout.alignment: Qt.AlignLeft
                accent: true
                text: qsTr("Send")
                enabled: Transmit.canSend
                onClicked: Transmit.send()
            }
        }

        // 剩余空间留白，保持控件靠上排列。
        Item {
            Layout.fillHeight: true
        }
    }
}
