// 信息栏宿主：仿 ElaMessageBar。每条提示高 60，按 position 停靠在四角之一（距边 20），从所在一侧滑入
// （350ms InOutSine）；停靠顶部时新提示排在旧提示下方，停靠底部时排在上方（间距 15）；
// 底部倒计时条走完后淡出（300ms）并让其余提示归位。
// 配色固定取 Ela 的四种类型色，不随主题变化，仅描边区分浅色/深色。
pragma ComponentBehavior: Bound

import QtQuick
import App

Item {
    id: host

    // 默认显示时长（毫秒），与旧版连接提示一致。
    property int defaultTimeout: 2500
    // 停靠位置：0 左上，1 右上，2 左下，3 右下。
    property int position: 0
    readonly property bool alignRight: position === 1 || position === 3
    readonly property bool alignBottom: position === 2 || position === 3
    // 提示条左边距、顶边距与条间距（Ela 为 20/20/15）。
    readonly property int horizontalMargin: 20
    readonly property int topMargin: 20
    readonly property int barSpacing: 15
    readonly property int barHeight: 60
    // 自增编号，用于区分同一模型位置上的不同提示。
    property int nextUid: 0

    // 弹出一条提示：kind 为 info/success/warning/error，timeout 缺省时取 defaultTimeout。
    function notify(kind, title, text, timeout) {
        barModel.append({
            uid: nextUid++,
            kind: kind,
            title: title,
            message: text,
            timeout: timeout === undefined ? defaultTimeout : timeout
        })
    }

    ListModel {
        id: barModel
    }

    Repeater {
        model: barModel

        delegate: Item {
            id: bar

            required property int index
            required property int uid
            required property string kind
            required property string title
            required property string message
            required property int timeout

            // 阴影宽度与圆角（Ela 为 6/6）。
            readonly property int shadowWidth: 6
            readonly property int borderRadius: 6
            // 倒计时百分比，100 → 0。
            property real timePercent: 100
            // 是否已滑入到位。
            property bool settled: false
            // 是否正在淡出。
            property bool ending: false

            readonly property color fillColor: {
                if (kind === "success")
                    return "#E0F6DD"
                if (kind === "warning")
                    return "#FFF4CE"
                if (kind === "error")
                    return "#FDE7E9"
                return "#F4F4F4"
            }
            readonly property color iconFill: {
                if (kind === "success")
                    return "#117710"
                if (kind === "warning")
                    return "#F8E223"
                if (kind === "error")
                    return "#BA2D20"
                return "#0066B4"
            }
            readonly property color progressColor: {
                if (kind === "success")
                    return "#3C964B"
                if (kind === "warning")
                    return "#C4AD59"
                if (kind === "error")
                    return "#CC5C65"
                return "#0066B4"
            }
            readonly property color closeHoverColor: {
                if (kind === "success")
                    return "#CADEC8"
                if (kind === "warning")
                    return "#5E4C22"
                if (kind === "error")
                    return "#F2DDE0"
                return "#DEDEDE"
            }

            // 标题宽度最多 100，正文紧随其后；总宽度按 Ela 公式计算，上限 500。
            readonly property int titleWidth: Math.min(100, Math.ceil(titleMetrics.advanceWidth) + 1)
            readonly property int leftPadding: 20
            readonly property int titleLeftSpacing: 30
            readonly property int textLeftSpacing: 15
            readonly property int closeButtonWidth: 30
            readonly property int closeButtonMargin: 20

            // 结束提示：淡出后从模型移除。
            function finish() {
                if (ending)
                    return
                ending = true
                fadeOut.start()
            }

            TextMetrics {
                id: titleMetrics
                font.family: Theme.fontFamily
                font.pixelSize: 16
                font.weight: Font.Bold
                text: bar.title
            }

            TextMetrics {
                id: textMetrics
                font.family: Theme.fontFamily
                font.pixelSize: 14
                font.weight: Font.Medium
                text: bar.message
            }

            width: Math.min(500, closeButtonMargin + leftPadding + titleLeftSpacing + textLeftSpacing + closeButtonWidth
                                 + Math.ceil(titleMetrics.advanceWidth) + Math.ceil(textMetrics.advanceWidth) + 2 * shadowWidth)
            height: host.barHeight
            z: 1000 + index
            // 顶部停靠自上而下排列，底部停靠自下而上排列：下标越大离停靠边越远。
            y: host.alignBottom ? host.height - host.topMargin - host.barHeight - index * (host.barHeight + host.barSpacing)
                                : host.topMargin + index * (host.barHeight + host.barSpacing)
            x: host.alignRight ? (settled ? host.width - width - host.horizontalMargin : host.width)
                               : (settled ? host.horizontalMargin : -width)

            Behavior on x {
                NumberAnimation { duration: 350; easing.type: Easing.InOutSine }
            }
            Behavior on y {
                enabled: bar.settled
                NumberAnimation { duration: 200; easing.type: Easing.InOutSine }
            }

            Component.onCompleted: settled = true

            // 滑入完成后开始倒计时。
            Timer {
                interval: 350
                running: true
                onTriggered: countdown.start()
            }

            NumberAnimation {
                id: countdown
                target: bar
                property: "timePercent"
                from: 100
                to: 0
                duration: bar.timeout
                onFinished: bar.finish()
            }

            NumberAnimation {
                id: fadeOut
                target: bar
                property: "opacity"
                to: 0
                duration: 300
                easing.type: Easing.InOutSine
                onFinished: barModel.remove(bar.index)
            }

            // 阴影：由外向内逐圈加深的描边。
            Repeater {
                model: bar.shadowWidth

                Rectangle {
                    required property int index
                    readonly property int inset: bar.shadowWidth - index
                    x: inset
                    y: inset
                    width: bar.width - inset * 2
                    height: bar.height - inset * 2
                    radius: bar.borderRadius + index
                    color: "transparent"
                    border.width: 1
                    border.color: Qt.rgba(Theme.dark ? 0x9C / 255 : 0x70 / 255,
                                          Theme.dark ? 0x9B / 255 : 0x70 / 255,
                                          Theme.dark ? 0x9E / 255 : 0x70 / 255,
                                          (bar.shadowWidth - index + 1) / 255)
                }
            }

            // 前景：类型底色 + 描边，底部倒计时条。
            Rectangle {
                id: foreground
                x: bar.shadowWidth
                y: bar.shadowWidth
                width: bar.width - bar.shadowWidth * 2
                height: bar.height - bar.shadowWidth * 2
                radius: bar.borderRadius
                color: bar.fillColor
                border.width: 1
                border.color: Theme.dark ? "#525052" : "#BEBABE"
                clip: true

                Rectangle {
                    x: 0
                    y: parent.height - 2
                    width: parent.width * bar.timePercent / 100
                    height: 3
                    radius: 2
                    color: bar.progressColor
                }
            }

            // 类型图标：直径 18 的圆。
            Rectangle {
                x: bar.leftPadding + 6 - 9
                y: bar.height / 2 - 9
                width: 18
                height: 18
                radius: 9
                color: bar.iconFill

                Text {
                    anchors.centerIn: parent
                    text: {
                        if (bar.kind === "success")
                            return Icons.accept
                        if (bar.kind === "error")
                            return Icons.close
                        if (bar.kind === "warning")
                            return "!"
                        return "i"
                    }
                    font.family: (bar.kind === "success" || bar.kind === "error") ? SystemTheme.iconFont : "Microsoft YaHei"
                    font.pixelSize: bar.kind === "error" ? 13 : (bar.kind === "success" ? 12 : 13)
                    font.bold: bar.kind === "warning" || bar.kind === "info"
                    color: bar.kind === "warning" ? "#000000" : "#FFFFFF"
                }
            }

            // 标题。
            Text {
                x: bar.leftPadding + bar.titleLeftSpacing
                width: bar.titleWidth
                height: bar.height
                verticalAlignment: Text.AlignVCenter
                text: bar.title
                wrapMode: Text.WrapAnywhere
                font.family: Theme.fontFamily
                font.pixelSize: 16
                font.weight: Font.Bold
                color: "#000000"
            }

            // 正文。
            Text {
                x: bar.leftPadding + bar.titleLeftSpacing + bar.titleWidth + bar.textLeftSpacing
                width: Math.max(0, bar.width - x - bar.closeButtonWidth - bar.closeButtonMargin / 2)
                height: bar.height - 2
                verticalAlignment: Text.AlignVCenter
                text: bar.message
                wrapMode: Text.WrapAnywhere
                elide: Text.ElideRight
                maximumLineCount: 2
                font.family: Theme.fontFamily
                font.pixelSize: 15
                font.weight: Font.Light
                color: "#000000"
            }

            // 关闭按钮：30x30，圆角 5，悬停底色随类型。
            Rectangle {
                id: closeButton
                x: bar.width - 10 - width
                y: (bar.height - height) / 2
                width: bar.closeButtonWidth
                height: 30
                radius: 5
                color: closeArea.containsMouse ? bar.closeHoverColor : "transparent"

                Text {
                    anchors.centerIn: parent
                    text: Icons.close
                    font.family: SystemTheme.iconFont
                    font.pixelSize: 17
                    color: bar.kind === "warning" ? "#FFFFFF" : "#000000"
                }

                MouseArea {
                    id: closeArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: bar.finish()
                }
            }
        }
    }
}
