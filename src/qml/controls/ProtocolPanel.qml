// 协议解析面板：选择/新建/删除协议配置，逐行编辑字段的名称、匹配HEX、长度与颜色。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import App

Item {
    id: protocolPanel

    // 配置下拉候选：首项“不启用”取值为 -1，其余取值为配置序号。
    readonly property var configModel: {
        const items = [{ text: qsTr("不启用"), value: -1 }]
        for (let index = 0; index < Protocol.configNames.length; ++index)
            items.push({ text: Protocol.configNames[index], value: index })
        return items
    }

    Column {
        anchors.fill: parent
        spacing: 7

        // 配置选择行：下拉框、新建与删除按钮。
        Row {
            id: selectorRow
            width: parent.width
            height: Theme.controlHeight
            spacing: 5

            ChoiceBox {
                id: configBox
                width: Math.max(0, selectorRow.width - addConfigButton.width - removeConfigButton.width
                                - selectorRow.spacing * 2)
                height: Theme.controlHeight
                font.pixelSize: Theme.fontCompact
                model: protocolPanel.configModel
                textRole: "text"
                valueRole: "value"
                currentIndex: count > 0 ? indexOfValue(Protocol.activeIndex) : -1
                onActivated: Protocol.activeIndex = currentValue

                HoverTip {
                    target: configBox
                    text: qsTr("选择要应用到报文的协议配置")
                }
            }

            // 新建配置。
            IconButton {
                id: addConfigButton
                width: 30
                height: Theme.controlHeight
                glyph: Icons.plus
                glyphSize: 14
                onClicked: Protocol.addConfig()

                HoverTip {
                    target: addConfigButton
                    text: qsTr("新建协议配置")
                }
            }

            // 删除当前配置。
            IconButton {
                id: removeConfigButton
                width: 30
                height: Theme.controlHeight
                glyph: Icons.trashCan
                glyphSize: 14
                enabled: Protocol.activeIndex >= 0
                onClicked: Protocol.removeActiveConfig()

                HoverTip {
                    target: removeConfigButton
                    text: qsTr("删除当前协议配置")
                }
            }
        }

        // 字段列表：未选择配置时为空。
        ListView {
            id: fieldList
            width: parent.width
            height: Math.max(0, protocolPanel.height - selectorRow.height - addFieldButton.height
                             - 14)
            clip: true

            // 滚动区视口底色。
            Rectangle {
                parent: fieldList
                anchors.fill: parent
                z: -1
                color: Theme.scrollViewport
            }
            spacing: 7
            model: Protocol.fields
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ThinScrollBar {}

            delegate: Row {
                id: fieldRow
                required property int index
                required property var modelData

                width: fieldList.width - 4
                spacing: 5

                // 颜色块：26x26，内缩 1.5 绘制圆角 5 色块，边框为窗口中间色，悬停时为高亮色。
                Item {
                    id: colorSwatch
                    width: 26
                    height: 26
                    anchors.verticalCenter: parent.verticalCenter

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 1.5
                        radius: 5
                        color: fieldRow.modelData.color
                        border.width: 1
                        border.color: swatchMouse.containsMouse ? "#0078D4" : "#A0A0A0"
                    }

                    MouseArea {
                        id: swatchMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            fieldColorDialog.selectedColor = fieldRow.modelData.color
                            fieldColorDialog.open()
                        }
                    }

                    HoverTip {
                        target: swatchMouse
                        text: qsTr("字段标记颜色")
                    }
                }

                // 字段名称。
                InputBox {
                    id: nameField
                    width: 60
                    height: Theme.controlHeight
                    anchors.verticalCenter: parent.verticalCenter
                    font.pixelSize: Theme.fontCompact
                    clearButtonEnabled: true
                    placeholderText: qsTr("名称")
                    text: fieldRow.modelData.name
                    onTextEdited: Protocol.setFieldName(fieldRow.index, text)

                    HoverTip {
                        target: nameField
                        text: qsTr("字段名称，仅用于识别")
                    }
                }

                // 匹配HEX。
                InputBox {
                    id: hexField
                    width: Math.max(0, fieldRow.width - colorSwatch.width - nameField.width
                                    - lengthField.width - removeFieldButton.width
                                    - fieldRow.spacing * 4)
                    height: Theme.controlHeight
                    anchors.verticalCenter: parent.verticalCenter
                    font.pixelSize: Theme.fontCompact
                    clearButtonEnabled: true
                    placeholderText: qsTr("匹配HEX")
                    text: fieldRow.modelData.hex
                    validator: RegularExpressionValidator {
                        regularExpression: /^[0-9A-Fa-f\s]*$/
                    }
                    onTextEdited: Protocol.setFieldHex(fieldRow.index, text)

                    HoverTip {
                        target: hexField
                        text: qsTr("只接受十六进制，填写后自动统计长度；留空表示该字段为任意字节")
                    }
                }

                // 字段长度，匹配HEX非空时由后端自动统计并锁定。
                InputBox {
                    id: lengthField
                    width: 42
                    height: Theme.controlHeight
                    anchors.verticalCenter: parent.verticalCenter
                    horizontalAlignment: TextInput.AlignHCenter
                    leftPadding: 4
                    rightPadding: 4
                    font.pixelSize: Theme.fontCompact
                    placeholderText: qsTr("长度")
                    readOnly: !fieldRow.modelData.lengthEditable
                    text: fieldRow.modelData.length > 0 ? String(fieldRow.modelData.length) : ""
                    validator: IntValidator {
                        bottom: 0
                        top: 4096
                    }
                    onTextEdited: {
                        const value = parseInt(text, 10)
                        Protocol.setFieldLength(fieldRow.index, isNaN(value) ? 0 : value)
                    }

                    HoverTip {
                        target: lengthField
                        text: lengthField.readOnly
                              ? qsTr("由匹配HEX自动统计（%1字节）").arg(lengthField.text)
                              : qsTr("匹配HEX为空，填写该字段占用的任意字节数")
                    }
                }

                // 删除该字段。
                IconButton {
                    id: removeFieldButton
                    width: 26
                    height: 26
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: Icons.cancel
                    glyphSize: 12
                    onClicked: Protocol.removeField(fieldRow.index)

                    HoverTip {
                        target: removeFieldButton
                        text: qsTr("删除该字段")
                    }
                }

                // 匹配HEX变化后只刷新本行的长度显示与可编辑状态，不重建整行。
                Connections {
                    target: Protocol
                    function onFieldChanged(changedIndex) {
                        if (changedIndex !== fieldRow.index)
                            return
                        const normalized = hexField.text.replace(/\s+/g, "")
                        if (normalized.length > 0) {
                            lengthField.text = String(Math.floor(normalized.length / 2))
                            lengthField.readOnly = true
                        } else {
                            lengthField.readOnly = false
                        }
                    }
                }

                // 字段颜色选择器。
                ColorDialog {
                    id: fieldColorDialog
                    title: qsTr("选择字段颜色")
                    onAccepted: Protocol.setFieldColor(fieldRow.index, selectedColor)
                }
            }
        }

        // 新增字段按钮，未选择配置时禁用。
        FlatButton {
            id: addFieldButton
            width: parent.width
            height: Theme.controlHeight
            font.pixelSize: Theme.fontCompact
            text: qsTr("+ 新增字段")
            enabled: Protocol.activeIndex >= 0
            onClicked: Protocol.addField()

            HoverTip {
                target: addFieldButton
                text: qsTr("为当前配置新增一个字段；字段按长度依次排列成一段特征")
            }
        }
    }
}
