// BLE 特征选择面板：按服务分组列出特征，为每个特征选择接收（Rx）与发送（Tx）。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import App

Popup {
    id: popup

    // 特征列表最大高度，超过时出现滚动。
    readonly property int listMaximumHeight: 320
    // 分组后的显示行，header 为服务标题行，其余为特征行。
    readonly property var rows: popup.buildRows(Connection.bleCharacteristics)

    width: 400
    padding: 10
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    /*****************************************************
    函数名称：buildRows(characteristics)
    入口参数：characteristics为 QML 特征列表
    出口参数：按服务分组的显示行数组
    函数功能：把特征列表转换为服务标题行与特征行组成的扁平列表
    *****************************************************/
    function buildRows(characteristics) {
        const rows = []
        let serviceUuid = ""
        for (let index = 0; index < characteristics.length; ++index) {
            const item = characteristics[index]
            if (item.serviceUuid !== serviceUuid) {
                serviceUuid = item.serviceUuid
                rows.push({ header: true, serviceUuid: item.serviceUuid, serviceName: item.serviceName })
            }
            rows.push({ header: false,
                        serviceUuid: item.serviceUuid,
                        uuid: item.uuid,
                        name: item.name,
                        canNotify: item.canNotify,
                        canWrite: item.canWrite,
                        rxEnabled: item.rxEnabled,
                        txSelected: item.txSelected })
        }
        return rows
    }

    /*****************************************************
    函数名称：shortUuid(uuid)
    入口参数：uuid为服务或特征的 UUID 字符串
    出口参数：短 UUID 文本
    函数功能：16 位蓝牙基础 UUID 只显示四位，其他 UUID 显示完整形式
    *****************************************************/
    function shortUuid(uuid) {
        const text = String(uuid).replace(/[{}]/g, "").toUpperCase()
        if (text.length === 36 && text.startsWith("0000")
                && text.endsWith("-0000-1000-8000-00805F9B34FB"))
            return text.substring(4, 8)
        return text
    }

    background: Rectangle {
        radius: Theme.radiusMenu
        color: Theme.menuBackground
        border.width: 1
        border.color: Theme.cardBorder
    }

    contentItem: Column {
        spacing: 6

        // 面板标题。
        Text {
            text: qsTr("BLE 特征 Rx/Tx")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontBody
            font.weight: Font.DemiBold
            color: Theme.text
        }

        // 无可用特征时的提示。
        Text {
            visible: popup.rows.length === 0
            text: qsTr("未发现可用特征")
            font.family: Theme.fontFamily
            font.pixelSize: Theme.fontCaption
            color: Theme.subtext
        }

        // 服务分组与特征行，超过最大高度时滚动。
        Flickable {
            id: listView
            visible: popup.rows.length > 0
            width: parent.width
            height: Math.min(popup.listMaximumHeight, rowsColumn.implicitHeight)
            contentWidth: width
            contentHeight: rowsColumn.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ThinScrollBar {}

            Column {
                id: rowsColumn
                width: listView.width - 8
                spacing: 2

                Repeater {
                    model: popup.rows

                    delegate: Column {
                        id: rowColumn

                        required property var modelData

                        width: rowsColumn.width
                        spacing: 2

                        // 服务分组标题：名称或短 UUID。
                        Text {
                            visible: rowColumn.modelData.header
                            width: parent.width
                            topPadding: 4
                            text: rowColumn.modelData.serviceName !== ""
                                  ? rowColumn.modelData.serviceName
                                  : popup.shortUuid(rowColumn.modelData.serviceUuid)
                            elide: Text.ElideRight
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontBody
                            font.weight: Font.DemiBold
                            color: Theme.text
                        }

                        // 特征行：名称或短 UUID + Rx 复选框 + Tx 单选。
                        RowLayout {
                            visible: !rowColumn.modelData.header
                            width: parent.width
                            spacing: 8

                            // 特征名称，鼠标悬停显示完整 UUID。
                            Text {
                                Layout.fillWidth: true
                                Layout.leftMargin: 12
                                text: rowColumn.modelData.name !== ""
                                      ? rowColumn.modelData.name
                                      : popup.shortUuid(rowColumn.modelData.uuid)
                                elide: Text.ElideRight
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.fontCaption
                                color: Theme.text

                                MouseArea {
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    acceptedButtons: Qt.NoButton
                                }
                            }

                            // 接收开关，仅支持通知的特征可用。
                            CheckBox {
                                visible: rowColumn.modelData.canNotify
                                text: qsTr("Rx")
                                checked: rowColumn.modelData.rxEnabled
                                onClicked: Connection.setBleRx(rowColumn.modelData.serviceUuid,
                                                               rowColumn.modelData.uuid, checked)
                            }

                            // 发送单选，仅支持写入的特征可用。
                            Item {
                                id: txSelector

                                visible: rowColumn.modelData.canWrite
                                Layout.preferredWidth: txSelector.implicitWidth
                                Layout.preferredHeight: Theme.controlHeight

                                implicitWidth: txLabel.implicitWidth + 20

                                Text {
                                    id: txLabel
                                    anchors.left: parent.left
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: qsTr("Tx")
                                    font.family: Theme.fontFamily
                                    font.pixelSize: Theme.fontCaption
                                    color: rowColumn.modelData.txSelected ? Theme.text : Theme.subtext
                                }

                                // 单选圆框。
                                Rectangle {
                                    anchors.left: txLabel.right
                                    anchors.leftMargin: 6
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: 14
                                    height: 14
                                    radius: 7
                                    color: "transparent"
                                    border.width: 1
                                    border.color: rowColumn.modelData.txSelected ? Theme.accentFill
                                                                                : Theme.controlBorder

                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: 7
                                        height: 7
                                        radius: 3.5
                                        color: Theme.accentFill
                                        visible: rowColumn.modelData.txSelected
                                    }
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: {
                                        // 再次点击已选中的特征表示不使用发送特征。
                                        if (rowColumn.modelData.txSelected)
                                            Connection.setBleTx("", "")
                                        else
                                            Connection.setBleTx(rowColumn.modelData.serviceUuid,
                                                                rowColumn.modelData.uuid)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
