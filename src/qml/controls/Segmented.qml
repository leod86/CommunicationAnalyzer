// 分段选择器：水平分段按钮组，选中段为 selection 底色。
pragma ComponentBehavior: Bound

import QtQuick
import App

Rectangle {
    id: segmented

    // 分段文本列表。
    property var items: []
    // 当前选中下标。
    property int currentIndex: 0
    // 分段文字字号。
    property int fontSize: Theme.fontBody
    // 选中下标变化信号。
    signal activated(int index)

    // 自然宽度：每段按文字宽度计算；实际宽度由外部决定时各段平分。
    implicitWidth: layout.naturalWidth + 4
    implicitHeight: Theme.controlHeight
    radius: Theme.radiusControl
    color: Theme.control
    border.width: 1
    border.color: Theme.controlBorder

    Row {
        id: layout
        anchors.fill: parent
        anchors.margins: 2
        spacing: 2

        // 各段按文字计算的自然宽度之和。
        property real naturalWidth: 0

        // 汇总各段自然宽度。
        function updateNaturalWidth() {
            let total = 0
            for (let i = 0; i < children.length; ++i) {
                if (children[i].naturalWidth !== undefined)
                    total += children[i].naturalWidth
            }
            naturalWidth = total + spacing * Math.max(0, segmented.items.length - 1)
        }

        Repeater {
            model: segmented.items
            delegate: Rectangle {
                id: segment
                required property int index
                required property var modelData
                readonly property real naturalWidth: Math.max(64, segmentText.implicitWidth + 20)
                // 按自然宽度占比分配实际宽度，空间不足时各段等比缩小并省略文字。
                width: layout.naturalWidth > 0
                       ? naturalWidth * (layout.width - layout.spacing * Math.max(0, segmented.items.length - 1))
                         / (layout.naturalWidth - layout.spacing * Math.max(0, segmented.items.length - 1))
                       : naturalWidth
                onNaturalWidthChanged: layout.updateNaturalWidth()
                Component.onCompleted: layout.updateNaturalWidth()
                height: layout.height
                radius: Theme.radiusSmallControl
                color: segmented.currentIndex === index ? Theme.selection
                                                       : (segmentMouse.containsMouse ? Theme.hover : "transparent")

                Text {
                    id: segmentText
                    anchors.centerIn: parent
                    width: Math.min(implicitWidth, segment.width - 8)
                    elide: Text.ElideRight
                    text: segment.modelData
                    font.family: Theme.fontFamily
                    font.pixelSize: segmented.fontSize
                    color: segmented.currentIndex === segment.index ? Theme.text : Theme.subtext
                }

                MouseArea {
                    id: segmentMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        segmented.currentIndex = segment.index
                        segmented.activated(segment.index)
                    }
                }
            }
        }
    }
}
