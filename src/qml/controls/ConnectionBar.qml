// 连接工具栏：传输方式、端口、串口参数、断帧时间、刷新与连接控制。
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import App

Item {
    id: connectionBar

    // 工具栏高度。
    implicitHeight: 44
    // 当前是否为 BLE 传输方式。
    readonly property bool bleMode: Connection.transport === 1
    // 连接后锁定硬件参数。
    readonly property bool locked: Connection.connected
    // 当前端口的提示文字。
    readonly property string portTip: {
        const ports = Connection.ports
        for (let index = 0; index < ports.length; ++index) {
            if (ports[index].id === Connection.currentPortId)
                return ports[index].tip
        }
        return ""
    }

    /*****************************************************
    函数名称：portIndex(portId)
    入口参数：portId为端口编号
    出口参数：该编号在端口列表中的下标，未找到返回 -1
    函数功能：把当前端口编号映射为下拉选择框的当前下标
    *****************************************************/
    function portIndex(portId) {
        const ports = Connection.ports
        for (let index = 0; index < ports.length; ++index) {
            if (ports[index].id === portId)
                return index
        }
        return -1
    }

    /*****************************************************
    函数名称：commitFrameTimeout()
    入口参数：无
    出口参数：无
    函数功能：提交断帧时间输入，非法输入回填当前生效值
    *****************************************************/
    function commitFrameTimeout() {
        const value = parseInt(frameTimeoutInput.text)
        if (!isNaN(value))
            Connection.frameTimeout = value
        frameTimeoutInput.text = Connection.frameTimeout
    }

    // 工具栏底部细分隔线。
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.cardBorder
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 8

        // 传输方式：仅有 BLE 通道时可选。
        ChoiceBox {
            id: transportBox

            visible: Connection.bleAvailable
            Layout.preferredWidth: 76
            Layout.preferredHeight: Theme.controlHeight
            model: [{ text: qsTr("串口"), value: 0 }, { text: qsTr("BLE"), value: 1 }]
            textRole: "text"
            valueRole: "value"
            currentIndex: Connection.transport
            enabled: !connectionBar.locked
            onActivated: Connection.transport = currentValue
        }

        // 端口列表：BLE 设备名称较长，使用更宽的显示区域与弹出列表。
        ChoiceBox {
            id: portBox

            Layout.preferredWidth: connectionBar.bleMode ? 240 : 140
            Layout.preferredHeight: Theme.controlHeight
            popupMinWidth: connectionBar.bleMode ? 360 : 0
            model: Connection.ports
            textRole: "text"
            valueRole: "id"
            currentIndex: connectionBar.portIndex(Connection.currentPortId)
            enabled: !connectionBar.locked
            onActivated: Connection.currentPortId = currentValue
            // 下拉展开期间挂起列表刷新，避免当前选择跳动。
            onPopupVisibleChanged: Connection.holdPortList = popupVisible
        }

        // 波特率。
        ChoiceBox {
            visible: !connectionBar.bleMode
            Layout.preferredWidth: 96
            Layout.preferredHeight: Theme.controlHeight
            model: Connection.baudRates
            currentIndex: Connection.baudRates.indexOf(Connection.baudRate)
            enabled: !connectionBar.locked
            onActivated: Connection.baudRate = currentText
        }

        // 数据位。
        ChoiceBox {
            visible: !connectionBar.bleMode
            Layout.preferredWidth: 72
            Layout.preferredHeight: Theme.controlHeight
            model: Connection.dataBitsOptions
            textRole: "text"
            valueRole: "value"
            // 引用 count 使模型就绪后重新求值，否则初始绑定得到 -1。
            currentIndex: count > 0 ? indexOfValue(Connection.dataBits) : -1
            enabled: !connectionBar.locked
            onActivated: Connection.dataBits = currentValue
        }

        // 校验位。
        ChoiceBox {
            visible: !connectionBar.bleMode
            Layout.preferredWidth: 96
            Layout.preferredHeight: Theme.controlHeight
            model: Connection.parityOptions
            textRole: "text"
            valueRole: "value"
            // 引用 count 使模型就绪后重新求值，否则初始绑定得到 -1。
            currentIndex: count > 0 ? indexOfValue(Connection.parity) : -1
            enabled: !connectionBar.locked
            onActivated: Connection.parity = currentValue
        }

        // 停止位。
        ChoiceBox {
            visible: !connectionBar.bleMode
            Layout.preferredWidth: 56
            Layout.preferredHeight: Theme.controlHeight
            model: Connection.stopBitsOptions
            textRole: "text"
            valueRole: "value"
            // 引用 count 使模型就绪后重新求值，否则初始绑定得到 -1。
            currentIndex: count > 0 ? indexOfValue(Connection.stopBits) : -1
            enabled: !connectionBar.locked
            onActivated: Connection.stopBits = currentValue
        }

        // 竖分隔线。
        Rectangle {
            Layout.preferredWidth: 1
            Layout.preferredHeight: 20
            Layout.alignment: Qt.AlignVCenter
            color: Theme.cardBorder
        }

        // 断帧等待时间，单位毫秒。
        Item {
            Layout.preferredWidth: 58
            Layout.preferredHeight: Theme.controlHeight

            InputBox {
                id: frameTimeoutInput

                anchors.fill: parent
                rightPadding: 24
                horizontalAlignment: TextInput.AlignLeft
                font.pixelSize: Theme.fontCaption
                validator: IntValidator { bottom: 1; top: 5000 }
                // 纯数字输入，Windows 下同时关闭输入法候选窗。
                inputMethodHints: Qt.ImhDigitsOnly
                onEditingFinished: connectionBar.commitFrameTimeout()
            }

            // 单位后缀。
            Text {
                anchors.right: parent.right
                anchors.rightMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                text: "ms"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.fontCaption
                color: Theme.faint
            }
        }

        // 刷新串口列表或重新扫描 BLE 设备。
        IconButton {
            id: refreshButton

            Layout.preferredWidth: 32
            Layout.preferredHeight: Theme.controlHeight
            glyph: Icons.refresh
            glyphSize: 16
            enabled: !connectionBar.locked
            onClicked: Connection.refresh()
        }

        // BLE 特征 Rx/Tx 选择，仅在 BLE 模式且已连接时可用。
        IconButton {
            id: bleCharacteristicButton

            visible: connectionBar.bleMode
            Layout.preferredWidth: 32
            Layout.preferredHeight: Theme.controlHeight
            glyph: Icons.listTree
            glyphSize: 16
            enabled: connectionBar.locked && connectionBar.bleMode
            onClicked: blePopup.opened ? blePopup.close() : blePopup.open()
        }

        // 弹性占位：参数控件靠左排列，连接按钮固定在最右侧。
        Item {
            Layout.fillWidth: true
        }

        // 连接开关。
        FlatButton {
            id: connectionButton

            Layout.preferredWidth: 80
            Layout.preferredHeight: Theme.controlHeight
            text: Connection.connected ? qsTr("已连接") : qsTr("连接")
            accent: Connection.connected
            enabled: Connection.connected || Connection.ports.length > 0
            onClicked: Connection.toggleConnection()
        }
    }

    // 悬停提示。
    HoverTip {
        target: portBox
        text: connectionBar.portTip
    }

    HoverTip {
        target: frameTimeoutInput
        text: qsTr("断帧等待时间")
    }

    HoverTip {
        target: refreshButton
        text: connectionBar.bleMode ? qsTr("清空并重新扫描 BLE 设备") : qsTr("刷新串口列表")
    }

    HoverTip {
        target: bleCharacteristicButton
        text: qsTr("BLE 特征 Rx/Tx")
    }

    // BLE 特征选择面板，弹出在特征按钮下方。
    BleCharacteristicPopup {
        id: blePopup

        parent: bleCharacteristicButton
        x: 0
        y: bleCharacteristicButton.height + 4
    }

    // 收发特征未自动识别时，连接成功后自动弹出特征选择面板。
    Connections {
        target: Connection

        function onBleCharacteristicPanelRequested() {
            if (bleCharacteristicButton.enabled)
                blePopup.open()
        }

        function onFrameTimeoutChanged() {
            if (!frameTimeoutInput.activeFocus)
                frameTimeoutInput.text = Connection.frameTimeout
        }
    }

    // 首次显示时回填已保存的断帧时间。
    Component.onCompleted: frameTimeoutInput.text = Connection.frameTimeout
}
