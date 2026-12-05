// BLE 设备选择框：外观同 ChoiceBox（高 32、圆角 4、1 像素描边、AngleDown 箭头），宽度按设备名自适应、不截断。
// 框内显示当前设备名（已连接时为已连接设备，未连接时为上次选择的设备）；展开后列出持续扫描到的设备，
// 列表随扫描实时更新（展开期间保持已有条目顺序，只刷新信号强度并追加新设备），点击条目即连接该设备。
// 悬停展开/离开收起与 ChoiceBox 一致，受 UiSettings.hoverOpenDropdown 控制。
// 未连接时（启动、切换到 BLE、断开或连接失败后）自动展开列表；自动展开的列表在鼠标进入前不随离开收起。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import App

T.AbstractButton {
    id: control

    // 最小宽度与最大宽度（最大宽度由宿主按可用空间设置）。
    property int minimumWidth: 140
    property int maximumWidth: 100000
    // 鼠标是否停留在弹出层上。
    property bool popupHovered: false
    // 悬停自动展开是否可用：鼠标仍在框内时收起后不再自动展开，移出后恢复。
    property bool hoverOpenArmed: true
    // 列表是自动展开的且鼠标尚未进入，此时不做离开自动收起。
    property bool autoOpened: false
    // 弹出项高度。
    readonly property int itemHeight: 36

    // 当前设备显示名（不含信号强度），找不到时为空。
    readonly property string currentName: {
        const ports = Connection.ports
        for (let index = 0; index < ports.length; ++index) {
            if (ports[index].id === Connection.currentPortId)
                return control.splitText(ports[index].text).name
        }
        return ""
    }
    readonly property string labelText: currentName !== "" ? currentName : qsTr("选择 BLE 设备")

    /*****************************************************
    函数名称：splitText(text)
    入口参数：text为设备描述，格式为“名称    -36 dBm”或仅名称
    出口参数：{ name, rssi }，无信号强度时 rssi 为空字符串
    函数功能：把设备描述拆成名称与信号强度
    *****************************************************/
    function splitText(text) {
        const match = /^(.*?)\s+(-?\d+) dBm$/.exec(text)
        return match ? { name: match[1], rssi: match[2] + " dBm" } : { name: text, rssi: "" }
    }

    /*****************************************************
    函数名称：syncDevices()
    入口参数：无
    出口参数：无
    函数功能：把最新设备列表同步到弹出列表：已有条目原位更新，消失的删除，新设备追加到末尾
    *****************************************************/
    function syncDevices() {
        const ports = Connection.ports
        const latest = {}
        for (let index = 0; index < ports.length; ++index)
            latest[ports[index].id] = ports[index]

        const present = {}
        for (let row = deviceModel.count - 1; row >= 0; --row) {
            const deviceId = deviceModel.get(row).deviceId
            if (latest[deviceId] === undefined) {
                deviceModel.remove(row)
                continue
            }
            const parts = control.splitText(latest[deviceId].text)
            deviceModel.setProperty(row, "name", parts.name)
            deviceModel.setProperty(row, "rssi", parts.rssi)
            present[deviceId] = true
        }

        for (let index = 0; index < ports.length; ++index) {
            if (present[ports[index].id])
                continue
            const parts = control.splitText(ports[index].text)
            deviceModel.append({ deviceId: ports[index].id, name: parts.name, rssi: parts.rssi })
        }
    }

    /*****************************************************
    函数名称：requestAutoOpen()
    入口参数：无
    出口参数：无
    函数功能：可见、可用且未连接时，稍后自动展开设备列表（等窗口与布局就绪）
    *****************************************************/
    function requestAutoOpen() {
        if (control.visible && control.enabled && !Connection.connected)
            autoOpenTimer.restart()
    }

    /*****************************************************
    函数名称：connectTo(deviceId)
    入口参数：deviceId为设备编号
    出口参数：无
    函数功能：选中设备并立即发起连接，收起列表
    *****************************************************/
    function connectTo(deviceId) {
        devicePopup.close()
        Connection.currentPortId = deviceId
        if (!Connection.connected)
            Connection.toggleConnection()
    }

    implicitWidth: Math.min(maximumWidth, Math.max(minimumWidth, Math.ceil(nameMetrics.advanceWidth) + leftPadding + rightPadding))
    implicitHeight: Theme.controlHeight
    hoverEnabled: true
    leftPadding: 12
    rightPadding: 34
    font.family: Theme.fontFamily
    font.pixelSize: Theme.fontBody

    onHoveredChanged: {
        if (!hovered)
            hoverOpenArmed = true
        else
            autoOpened = false
    }
    onClicked: devicePopup.visible ? devicePopup.close() : devicePopup.open()
    onVisibleChanged: requestAutoOpen()
    // 断开或连接失败后选择框重新可用。
    onEnabledChanged: requestAutoOpen()
    Component.onCompleted: requestAutoOpen()

    // 自动展开延时：等窗口显示、布局完成后再弹出。
    Timer {
        id: autoOpenTimer
        interval: 300
        onTriggered: {
            if (control.visible && control.enabled && !Connection.connected && !devicePopup.visible) {
                control.autoOpened = true
                devicePopup.open()
            }
        }
    }

    TextMetrics {
        id: nameMetrics
        font: control.font
        text: control.labelText
    }

    // 鼠标移入后短暂停留即自动展开设备列表。
    Timer {
        interval: 250
        running: UiSettings.hoverOpenDropdown && control.hovered && control.hoverOpenArmed && control.enabled
                 && !devicePopup.visible
        onTriggered: devicePopup.open()
    }

    // 鼠标离开选择框和弹出层一段时间后自动收起。
    Timer {
        interval: 350
        running: UiSettings.hoverOpenDropdown && devicePopup.visible && !control.hovered && !control.popupHovered
                 && !control.autoOpened
        onTriggered: devicePopup.close()
    }

    // 展开期间设备列表变化时同步。
    Connections {
        target: Connection
        enabled: devicePopup.visible
        function onPortsChanged() { control.syncDevices() }
    }

    ListModel {
        id: deviceModel
    }

    contentItem: Text {
        text: control.labelText
        font: control.font
        // 已连接时锁定选择但保持正文色，名称完整可读。
        color: control.enabled || Connection.connected ? Theme.basicText : Theme.basicTextDisable
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    // 展开箭头：AngleDown 14px，展开时翻转。
    Text {
        x: control.width - width - 12
        y: (control.height - height) / 2
        text: Icons.angleDown
        font.family: SystemTheme.iconFont
        font.pixelSize: 14
        rotation: devicePopup.visible ? -180 : 0
        color: control.enabled ? Theme.basicText : Theme.basicTextDisable

        Behavior on rotation {
            NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
        }
    }

    background: Rectangle {
        radius: Theme.controlRadius
        border.width: 1
        border.color: Theme.controlBorder
        color: !control.enabled ? Theme.basicDisable
               : control.pressed ? Theme.controlPressed
               : (control.hovered || devicePopup.visible) ? Theme.controlHover : Theme.control
    }

    T.Popup {
        id: devicePopup

        y: control.height + 4
        width: Math.max(control.width, 360)
        implicitHeight: headerRow.height + Math.min(deviceList.contentHeight, control.itemHeight * 10) + topPadding + bottomPadding
        padding: 4

        // 打开时按当前排序（信号强度）重建列表。
        onAboutToShow: {
            deviceModel.clear()
            control.syncDevices()
        }
        onClosed: {
            control.autoOpened = false
            control.popupHovered = false
            if (control.hovered)
                control.hoverOpenArmed = false
        }

        enter: Transition {
            NumberAnimation { property: "opacity"; from: 0.0; to: 1.0; duration: 150 }
        }

        background: Rectangle {
            radius: Theme.radiusMenu
            color: Theme.popupBase
            border.width: 1
            border.color: Theme.popupBorder
        }

        contentItem: Column {
            // 跟踪鼠标是否在弹出层内，用于离开后自动收起。
            HoverHandler {
                onHoveredChanged: {
                    control.popupHovered = hovered
                    // 鼠标进入过列表后恢复离开自动收起。
                    if (hovered)
                        control.autoOpened = false
                }
            }

            // 扫描状态：小字次要色。
            Item {
                id: headerRow
                width: parent.width
                height: 28

                Text {
                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: deviceModel.count === 0 ? qsTr("正在扫描附近的 BLE 设备…")
                                                  : (Connection.bleScanning ? qsTr("正在扫描，点击设备即连接")
                                                                            : qsTr("点击设备即连接"))
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.fontCaption
                    color: Theme.subtext
                }
            }

            ListView {
                id: deviceList
                width: parent.width
                height: Math.min(contentHeight, control.itemHeight * 10)
                clip: true
                model: deviceModel
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ThinScrollBar {}

                delegate: T.ItemDelegate {
                    id: entry
                    required property string deviceId
                    required property string name
                    required property string rssi
                    readonly property bool isCurrent: entry.deviceId === Connection.currentPortId

                    width: ListView.view.width
                    height: control.itemHeight
                    hoverEnabled: true
                    onClicked: control.connectTo(entry.deviceId)

                    background: Rectangle {
                        radius: Theme.controlRadius
                        color: {
                            if (entry.isCurrent)
                                return entry.hovered ? Theme.basicSelectedHoverAlpha : Theme.basicSelectedAlpha
                            return entry.hovered ? Theme.basicHoverAlpha : "transparent"
                        }

                        // 当前设备主色竖标记。
                        Rectangle {
                            visible: entry.isCurrent
                            y: (parent.height - height) / 2
                            width: 3
                            height: 16
                            radius: 1.5
                            color: Theme.primaryNormal
                        }
                    }

                    contentItem: Item {
                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 12
                            anchors.right: rssiText.left
                            anchors.rightMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            text: entry.name
                            font: control.font
                            color: Theme.basicText
                            elide: Text.ElideRight
                        }

                        Text {
                            id: rssiText
                            anchors.right: parent.right
                            anchors.rightMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            text: entry.rssi
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.fontCaption
                            color: Theme.subtext
                        }
                    }
                }
            }
        }
    }
}
