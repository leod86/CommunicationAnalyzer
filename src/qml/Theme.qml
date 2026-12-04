// 主题令牌：Fluent 风格的配色、圆角、字号、尺寸与动画时长，随 SystemTheme.dark 切换。
pragma Singleton

import QtQuick
import App

QtObject {
    // 是否使用暗色令牌。
    readonly property bool dark: SystemTheme.dark
    // 是否使用 Mica 背景：窗口与导航透明，卡片/悬停改用半透明叠加色（参照 WinUI 的 Mica 配色）。
    readonly property bool mica: SystemTheme.mica

    // 基础配色。
    readonly property color background: mica ? "transparent" : (dark ? "#202020" : "#F9F9F9")
    readonly property color layer: dark ? "#272727" : "#FFFFFF"
    readonly property color page: mica ? "transparent" : (dark ? "#202020" : "#F3F3F3")
    readonly property color text: dark ? "#F3F3F3" : "#1B1B1B"
    readonly property color subtext: dark ? "#B8B8B8" : "#5C5C5C"
    readonly property color faint: dark ? "#8A8A8A" : "#7A7A7A"
    readonly property color hover: mica ? (dark ? "#0FFFFFFF" : "#0A000000") : (dark ? "#292929" : "#F1F1F1")
    readonly property color selection: mica ? (dark ? "#15FFFFFF" : "#12000000") : (dark ? "#383838" : "#E3E3E3")

    // 卡片与控件底色。
    readonly property color cardFill: mica ? (dark ? "#0DFFFFFF" : "#80FFFFFF") : (dark ? "#2B2B2B" : "#FBFBFB")
    readonly property color cardBorder: mica ? (dark ? "#19000000" : "#0F000000") : (dark ? "#1D1D1D" : "#E5E5E5")
    readonly property color control: dark ? "#373737" : "#FFFFFF"
    readonly property color controlBorder: dark ? "#444444" : "#D5D5D5"

    // 菜单与弹出层。
    readonly property color menuBackground: dark ? "#2C2C2C" : "#F9F9F9"
    readonly property color menuHover: dark ? "#3A3A3A" : "#ECECEC"

    // 语义色。
    readonly property color danger: dark ? "#FF99A4" : "#C42B1C"
    readonly property color dangerFill: "#C42B1C"
    readonly property color success: dark ? "#6CCB5F" : "#0F7B0F"
    readonly property color caution: dark ? "#FCE100" : "#9D5D00"
    readonly property color accentText: "#FFFFFF"
    readonly property color closeHover: "#C42B1C"
    readonly property color closePressed: "#C84031"

    // 强调色：暗色下提亮系统强调色，亮色下使用原值。
    // 系统强调色可能很深（如深蓝），暗色下把亮度抬到 0.68 以上，亮色下压到 0.45 以下，保证与背景对比。
    readonly property color accent: dark
        ? Qt.hsla(SystemTheme.accent.hslHue, SystemTheme.accent.hslSaturation, Math.max(SystemTheme.accent.hslLightness, 0.68), 1)
        : Qt.hsla(SystemTheme.accent.hslHue, SystemTheme.accent.hslSaturation, Math.min(SystemTheme.accent.hslLightness, 0.45), 1)
    // 强调色填充（白字按钮底色）。
    // 按钮填充（白字）：亮度限定在 0.32~0.45，深色强调色在暗色背景上仍可辨认。
    readonly property color accentFill: Qt.hsla(SystemTheme.accent.hslHue, SystemTheme.accent.hslSaturation,
                                                Math.min(Math.max(SystemTheme.accent.hslLightness, dark ? 0.40 : 0.32), 0.45), 1)

    // 圆角。
    readonly property int radiusCard: 6
    readonly property int radiusLargeCard: 8
    readonly property int radiusControl: 4
    readonly property int radiusSmallControl: 3
    readonly property int radiusMenu: 8
    readonly property int radiusMenuItem: 4
    readonly property int radiusRow: 6

    // 字号。
    readonly property int fontCaption: 13
    readonly property int fontBody: 14
    readonly property int fontSubtitle: 20
    readonly property int fontTitle: 28
    // 字体族。
    readonly property string fontFamily: "Segoe UI Variable Text"
    readonly property string fontFamilyFallback: "Microsoft YaHei UI"

    // 尺寸。
    readonly property int titleBarHeight: 32
    readonly property int captionButtonWidth: 46
    readonly property int navWidth: 220
    readonly property int navCompactWidth: 48
    readonly property int navItemHeight: 36
    readonly property int controlHeight: 32
    readonly property int rowInset: 6

    // 动画时长（毫秒）。
    readonly property int animFast: 100
    readonly property int animMove: 200
}
