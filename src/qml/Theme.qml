// 主题令牌：配色与尺寸逐项取自旧版界面所用的 ElaWidgetTools（ElaThemePrivate 色表与各控件绘制参数），随 SystemTheme.dark 切换。
pragma Singleton

import QtQuick
import App

QtObject {
    // 是否为深色主题。
    readonly property bool dark: SystemTheme.dark
    // 窗口效果：0 Normal，1 ElaMica，2 Mica，3 Mica-Alt，4 Acrylic，5 Dwm-Blur。
    readonly property int windowDisplayMode: SystemTheme.windowDisplayMode
    // 窗口底色是否透明（除 Normal 外都由系统背景或 ElaMica 图片绘制底色）。
    readonly property bool transparentWindow: windowDisplayMode !== 0

    // ---- 主题色 ----
    // 可选主题色：name 名称，light/dark 为浅色/深色主题下的主色（首项为 Ela 默认蓝）。
    readonly property var accentPresets: [
        { name: qsTr("蓝"), light: "#0067C0", dark: "#4CC2FF" },
        { name: qsTr("紫"), light: "#6B4FBB", dark: "#B9A6FF" },
        { name: qsTr("粉"), light: "#B4009E", dark: "#F28BD8" },
        { name: qsTr("红"), light: "#C42B1C", dark: "#FF99A4" },
        { name: qsTr("橙"), light: "#C25400", dark: "#FFA25F" },
        { name: qsTr("绿"), light: "#107C10", dark: "#6CCB5F" },
        { name: qsTr("青"), light: "#007C7C", dark: "#4FD1C5" },
        { name: qsTr("石墨"), light: "#4A5459", dark: "#A8B4BA" }
    ]
    readonly property var accentPreset: accentPresets[Math.max(0, Math.min(accentPresets.length - 1, UiSettings.accentIndex))]
    // 是否正在使用 Windows 强调色。
    readonly property bool useSystemAccent: UiSettings.followSystemAccent && SystemTheme.systemAccentAvailable
    // 主色及悬停、按下色：浅色主题逐级变浅，深色主题逐级变暗（比例取自 Ela 默认蓝）。
    readonly property color primaryNormal: useSystemAccent ? (dark ? SystemTheme.systemAccentDark : SystemTheme.systemAccentLight)
                                                           : (dark ? accentPreset.dark : accentPreset.light)
    readonly property color primaryHover: dark ? Qt.darker(primaryNormal, 1.07) : Qt.lighter(primaryNormal, 1.12)
    readonly property color primaryPress: dark ? Qt.darker(primaryNormal, 1.15) : Qt.lighter(primaryNormal, 1.24)

    readonly property color windowBase: dark ? "#202020" : "#ECECEC"
    readonly property color windowCentralStackBase: dark ? "#3C3E3E3E" : "#5AF8F8F8"

    readonly property color popupBorder: dark ? "#474747" : "#C8C8C8"
    readonly property color popupBorderHover: dark ? "#545454" : "#BCBCBC"
    readonly property color popupBase: dark ? "#2C2C2C" : "#F6F6F6"
    readonly property color popupHover: dark ? "#383838" : "#EEEEEE"

    readonly property color dialogBase: dark ? "#1F1F1F" : "#F7F7F7"
    readonly property color dialogLayoutArea: dark ? "#202020" : "#EDEDED"

    readonly property color basicText: dark ? "#FFFFFF" : "#000000"
    readonly property color basicTextInvert: dark ? "#000000" : "#FFFFFF"
    readonly property color basicDetailsText: dark ? "#ADADB0" : "#878787"
    readonly property color basicTextNoFocus: "#86868A"
    readonly property color basicTextDisable: dark ? "#A7A7A7" : "#B6B6B6"
    readonly property color basicTextPress: dark ? "#BBBBBF" : "#5A5A5D"
    readonly property color basicTextCategory: dark ? "#CCCCCE" : "#5C5C5F"

    readonly property color basicBorder: dark ? "#4B4B4B" : "#D6D6D6"
    readonly property color basicBorderDeep: dark ? "#5C5C5C" : "#9A9A9A"
    readonly property color basicBorderHover: dark ? "#575757" : "#C8C8C8"
    readonly property color basicBase: dark ? "#343434" : "#FDFDFD"
    readonly property color basicBaseDeep: dark ? "#616161" : "#E6E6E6"
    readonly property color basicDisable: dark ? "#2A2A2A" : "#F5F5F5"
    readonly property color basicHover: dark ? "#404040" : "#F3F3F3"
    readonly property color basicPress: dark ? "#3A3A3A" : "#F7F7F7"
    readonly property color basicSelectedHover: dark ? "#383838" : "#EBEBEB"
    readonly property color basicBaseLine: dark ? "#454545" : "#D1D1D1"
    readonly property color basicHemline: dark ? "#9A9A9A" : "#868686"
    readonly property color basicIndicator: "#757C87"
    readonly property color basicChute: dark ? "#636363" : "#B3B3B3"

    readonly property color basicAlternating: dark ? "#7D454545" : "#A0EFEFEF"
    readonly property color basicBaseAlpha: dark ? "#5F2D2D2D" : "#A0FAFAFA"
    readonly property color basicBaseDeepAlpha: dark ? "#5F727272" : "#A0C8C8C8"
    readonly property color basicHoverAlpha: dark ? "#4B4B4B4B" : "#6ECECECE"
    readonly property color basicPressAlpha: dark ? "#374B4B4B" : "#50D0D0D0"
    readonly property color basicSelectedAlpha: dark ? "#4B4B4B4B" : "#6ECECECE"
    readonly property color basicSelectedHoverAlpha: dark ? "#374B4B4B" : "#50D0D0D0"

    readonly property color statusDanger: "#E81123"
    // 旧版 QScrollArea 视口的默认窗口底色（多字符串发送、协议字段列表的背景）。
    readonly property color scrollViewport: dark ? "#1E1E1E" : "#F0F0F0"
    readonly property color scrollBarHandle: dark ? "#9F9F9F" : "#8A8A8A"
    readonly property color toggleSwitchNoToggledCenter: dark ? "#D0D0D0" : "#6A6A6A"

    // ---- 兼容旧令牌名（映射到 Ela 色表） ----
    readonly property color background: transparentWindow ? "transparent" : windowBase
    readonly property color layer: basicBase
    readonly property color page: "transparent"
    readonly property color text: basicText
    readonly property color subtext: basicDetailsText
    readonly property color faint: basicTextNoFocus
    readonly property color hover: basicHoverAlpha
    readonly property color selection: basicSelectedAlpha
    readonly property color cardFill: basicBaseAlpha
    readonly property color cardBorder: basicBorder
    readonly property color control: basicBase
    readonly property color controlBorder: basicBorder
    // 控件悬停、按下底色（Win顺 controlHover/controlPressed 的位置，沿用本程序配色）。
    readonly property color controlHover: basicHover
    readonly property color controlPressed: basicPress
    // 分段选择的轨道、选中块与选中块描边。
    readonly property color track: dark ? "#0BFFFFFF" : "#0D000000"
    readonly property color chipActive: basicBase
    readonly property color chipBorder: basicBorder
    // 导航与列表选中底色：主题色淡染。
    readonly property color accentTint: Qt.rgba(primaryNormal.r, primaryNormal.g, primaryNormal.b, dark ? 0.12 : 0.095)
    // 列表行、导航项的悬停与按下底色（Win顺 hover/pressed）。
    readonly property color hoverFill: dark ? Qt.rgba(1, 1, 1, 0.05) : Qt.rgba(0, 0, 0, 0.035)
    readonly property color pressFill: dark ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0, 0, 0, 0.07)
    // 卡片内分隔线。
    readonly property color divider: dark ? "#2E2E2E" : "#EAEAEA"
    readonly property color menuBackground: popupBase
    readonly property color menuHover: popupHover
    readonly property color danger: statusDanger
    readonly property color dangerFill: statusDanger
    readonly property color success: dark ? "#6CCB5F" : "#0F7B0F"
    readonly property color caution: dark ? "#FCE100" : "#9D5D00"
    readonly property color accent: primaryNormal
    readonly property color accentFill: primaryNormal
    readonly property color accentText: basicTextInvert
    readonly property color closeHover: statusDanger
    readonly property color closePressed: statusDanger

    // 圆角（ElaComboBox/ToggleButton/PushButton 3，ToolButton 4，LineEdit 6，导航项 5，中央区域 10）。
    readonly property int radiusCard: 6
    readonly property int radiusLargeCard: 8
    readonly property int radiusControl: 3
    readonly property int radiusSmallControl: 3
    readonly property int radiusToolButton: 4
    readonly property int radiusLineEdit: 6
    readonly property int radiusMenu: 8
    readonly property int radiusMenuItem: 5
    readonly property int radiusRow: 6
    // Win顺 圆角：控件 4、细线 1。
    readonly property int controlRadius: 4
    readonly property int lineRadius: 1

    // 字号：Ela 全局字体 13px，紧凑控件为 0.85 倍取整 11px。
    readonly property int fontCompact: 14
    readonly property int fontCaption: 12
    readonly property int fontBody: 14
    // 页面标题与分区标题（Win顺 紧凑档：24 / 16）。
    readonly property int fontDisplay: 24
    readonly property int fontSection: 16
    readonly property int fontButton: 15
    readonly property int fontSubtitle: 18
    readonly property int fontTitle: 28
    // 字体族（Ela 全局设置 Microsoft YaHei）。
    readonly property string fontFamily: "Microsoft YaHei"
    readonly property string fontFamilyFallback: "Microsoft YaHei UI"

    // 尺寸。
    readonly property int titleBarHeight: 45
    readonly property int captionButtonWidth: 40
    readonly property int captionButtonHeight: 30
    readonly property int navWidth: 236
    readonly property int navCompactWidth: 60
    readonly property int navItemHeight: 36
    readonly property int controlHeight: 32
    readonly property int compactHeight: 30
    readonly property int rowInset: 6

    // 动画时长（毫秒）。
    readonly property int animFast: 100
    readonly property int animMove: 255
}
