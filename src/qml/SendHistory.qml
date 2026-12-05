// 发送历史：单条发送与多字符串发送共用。文本与 HEX 分开记录（最近的在前、去重、最多 50 条），
// 保存在设置 sendHistory 分组的 text / hex 键（JSON 字符串数组）。
pragma Singleton

import QtCore
import QtQuick

QtObject {
    id: history

    // 每类历史的条目上限。
    readonly property int limit: 50
    // 文本历史，最近的在前。
    property var textItems: []
    // HEX 历史，最近的在前。
    property var hexItems: []

    property Settings store: Settings {
        category: "sendHistory"
    }

    /*****************************************************
    函数名称：items(key)
    入口参数：key为历史类别，"text" 或 "hex"
    出口参数：该类别的历史条目
    函数功能：按类别取历史条目
    *****************************************************/
    function items(key) {
        return key === "hex" ? hexItems : textItems
    }

    /*****************************************************
    函数名称：save(key, list)
    入口参数：key为历史类别，list为新的条目列表
    出口参数：无
    函数功能：更新指定类别的历史并写入设置
    *****************************************************/
    function save(key, list) {
        if (key === "hex")
            hexItems = list
        else
            textItems = list
        store.setValue(key, JSON.stringify(list))
    }

    /*****************************************************
    函数名称：remember(key, value)
    入口参数：key为历史类别，value为发送的内容
    出口参数：无
    函数功能：把内容记入历史最前面，去重并截断到上限
    *****************************************************/
    function remember(key, value) {
        if (value === undefined || value === "")
            return
        const list = items(key).filter(item => item !== value)
        list.unshift(value)
        save(key, list.slice(0, limit))
    }

    /*****************************************************
    函数名称：forget(key, value)
    入口参数：key为历史类别，value为要删除的条目
    出口参数：无
    函数功能：从历史中删除指定条目
    *****************************************************/
    function forget(key, value) {
        save(key, items(key).filter(item => item !== value))
    }

    /*****************************************************
    函数名称：load(key)
    入口参数：key为历史类别
    出口参数：读取到的条目列表，格式不对时为空列表
    函数功能：从设置读取指定类别的历史
    *****************************************************/
    function load(key) {
        try {
            const saved = JSON.parse(store.value(key, "[]"))
            return Array.isArray(saved) ? saved.filter(item => typeof item === "string") : []
        } catch (error) {
            return []
        }
    }

    Component.onCompleted: {
        textItems = load("text")
        hexItems = load("hex")
    }
}
