// 图标码点常量：随程序打包的 ElaAwesome 字体（与旧版 Ela 界面同一套图标），字符串形式直接作为 text 使用。
pragma Singleton

import QtQuick

QtObject {
    // 导航与功能图标。
    readonly property string table: ""
    readonly property string satellite: ""
    readonly property string settings: ""
    readonly property string info: ""
    readonly property string menu: ""
    readonly property string arrowLeft: ""
    readonly property string arrowRight: ""
    readonly property string chevronLeft: ""
    readonly property string chevronRight: ""
    readonly property string chevronDown: ""
    readonly property string angleDown: ""
    readonly property string close: ""
    readonly property string maximize: ""
    readonly property string restore: ""
    readonly property string minimize: ""
    readonly property string pin: ""
    readonly property string pinned: ""
    readonly property string moonStars: ""
    readonly property string sunBright: ""
    readonly property string accept: ""
    readonly property string cancel: ""
    readonly property string refresh: ""
    readonly property string listTree: ""
    readonly property string plus: ""
    readonly property string copy: ""
    readonly property string search: ""

    // 收发显示工具栏图标。
    readonly property string clock: ""
    readonly property string fileLines: ""
    readonly property string eye: ""
    readonly property string circle: ""
    readonly property string pause: ""
    readonly property string play: ""
    readonly property string trash: ""
    readonly property string trashCan: ""

    // 信息栏图标。
    readonly property string infoOutline: ""
    readonly property string successIcon: ""
    readonly property string warning: ""
    readonly property string error: ""
}
