// 界面交互设置：保存在设置 ui 分组，供各控件直接读取。
pragma Singleton

import QtCore

Settings {
    category: "ui"

    // 鼠标停留在下拉框上时自动展开，离开后自动收起。
    property bool hoverOpenDropdown: true
    // 点击收发记录区域时自动折叠功能面板。
    property bool collapsePanelOnLogClick: false
    // 消息提示位置：0 左上，1 右上，2 左下，3 右下。
    property int infoBarPosition: 0
    // 主题色是否跟随 Windows 强调色（默认跟随，读不到时退回 accentIndex）。
    property bool followSystemAccent: true
    // 自选主题色下标，对应 Theme.accentPresets。
    property int accentIndex: 0
}
