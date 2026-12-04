# 架构与代码地图

界面层为 Qt Quick / QML（参照 LingCore/WinShun 的 Fluent 风格），不依赖任何第三方 UI 库。
业务层为 C++，通过 QML 单例/QML_ELEMENT 暴露给界面。Qt 6.6，CMake + Ninja。

## 目录

| 目录 | 内容 |
|---|---|
| `src/main.cpp` | 设置原生文字渲染，创建 QGuiApplication、QQmlApplicationEngine，注册后端单例，`loadFromModule("App","Main")`，启动更新检查 |
| `src/platform/` | 与 Windows 相关的 C++ QML 类型：`SystemTheme`、`WindowFrame` |
| `src/communication/` | `SerialController`、`BleController`（仅 MSVC 有 Qt Bluetooth 时编译，宏 `COMMUNICATION_ANALYZER_HAS_BLE`） |
| `src/protocol/` | `Rtcm3Parser` |
| `src/update/` | `UpdateManager`（QML 单例 `Updater`） |
| `src/viewmodels/` | 暴露给 QML 的页面后端 |
| `src/qml/` | QML 模块 `App`：`Main.qml`、`Theme.qml`、`Icons.qml`、`controls/`、`pages/` |

## QML 模块 `App`

- CMake：`qt_add_qml_module(CommunicationAnalyzer URI App VERSION 1.0 ...)`，资源前缀用 Qt 6.6 默认（QTP0001 NEW，`/qt/qml/App/`）。
- `ChoiceBox` 禁用滚轮（`wheelEnabled: false`）；绑定 `currentIndex: count > 0 ? indexOfValue(x) : -1`，否则模型就绪前求值得到 -1 且不再更新。
- 控件一律基于 `QtQuick.Templates as T` 自绘，颜色/尺寸只取 `Theme` 令牌，禁止在页面里硬编码颜色。
- 页面顺序（`Main.qml` 中 `StackLayout` 下标）：0 串口监视、1 RTCM3 解析；底部：2 设置、3 关于。

### 单例

| 名称 | 类型 | 要点 |
|---|---|---|
| `SystemTheme` | C++ `QML_SINGLETON` | `micaSupported`（build ≥ 22621）、`micaEnabled`（存 `appearance/mica`，默认开）、`mica`（生效值）；`mode`（0 跟随系统/1 浅色/2 深色，存 `appearance/themeMode`）、`dark`（生效值）、`accent`（Windows 强调色，取 `QGuiApplication::palette()` 的 `QPalette::Accent`，系统变化时更新）、`iconFont`（有 "Segoe Fluent Icons" 用它，否则 "Segoe MDL2 Assets"） |
| `Theme` | `Theme.qml` singleton | Fluent 令牌，随 `SystemTheme.dark` 切换（见下表） |
| `Icons` | `Icons.qml` singleton | Segoe Fluent 图标码点常量（字符串） |
| `Connection` | C++ `ConnectionController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Connection)`+`QML_SINGLETON`） | main.cpp 在引擎前创建唯一实例，`create()` 返回它（CppOwnership）。内部持有 `SerialController`/`BleController` 并完成全部连线。属性：transport、bleAvailable、ports[{id,text,tip}]、currentPortId、baudRate(s)、dataBits/parity/stopBits(+Options[{text,value}])、frameTimeout、connected、bleScanning、statusText、holdPortList（端口下拉展开时挂起 BLE 列表刷新）、bleCharacteristics。方法：refresh、toggleConnection、send、setBleRx、setBleTx。信号：notify(kind,title,text)、dataReceived、dataSent、rawDataReceived、bleCharacteristicPanelRequested |
| `Traffic` | C++ `TrafficController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Traffic)`+`QML_SINGLETON`） | main.cpp 在引擎前创建并连到 `Connection.dataReceived/dataSent`。`TrafficView` 用 `attachDocument(textEdit.textDocument)` 交出文档，控制器用 QTextCursor 追加（记录上限 10000 条/32 MB，文档 20000 块/16M 字符）。属性：displayMode（0 文本/1 HEX/2 HEX 对照）、showTime、utf8、showRx、showTx、fontSize、pauseScroll、logging、transferText、selectionText、empty、searchQuery（150 ms 防抖）、searchResults[{blockId,text}]、dark、textColor。方法：clear、startLog(folder)、stopLog、logDirectory、updateSelection、blockPosition、rerender。信号：notify、appended、rerendered。每帧文档块用 `QTextBlock::userState` 存稳定编号供搜索定位；`setByteColorProvider` 预留给协议着色 |
| `Transmit` | C++ `TransmitController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Transmit)`+`QML_SINGLETON`） | main.cpp 构造时传入 `ConnectionController*`，经 `send()` 发出。属性：textInput/hexInput（互相同步）、hexMode、checksum（0 none/1 XOR8/2 SUM8/3 CRC16）+checksumOptions、suffix（0 无/1 \n/2 \r\n/3 \r）+suffixOptions、interval（10~600000）、continuous、canSend、quickItems（50 项 {mode,content,valid}）。方法：send、setContinuous、setQuickItem（不发 quickItemsChanged，避免列表重建丢焦点）、quickItem(i)（行创建时读最新值）、sendQuick。信号：notify。设置键沿用旧版 transmit/*、quickSend/<i>/* |
| `Protocol` | C++ `ProtocolController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Protocol)`+`QML_SINGLETON`） | main.cpp 构造时传入 `TrafficController*`。属性：configNames、activeIndex（-1 不启用）、fields（当前配置 [{name,hex,length,lengthEditable,color}]）。方法：addConfig、removeActiveConfig、addField、removeField、setFieldName/Hex/Length/Color。文字编辑不发 fieldsChanged，hex 改动导致长度变化时发 fieldChanged(i)；任何变化都保存（protocol/configs JSON、protocol/activeIndex，与旧版兼容），并通过 `Traffic.setByteColorProvider` 着色，120 ms 防抖后 rerender |
| `Rtcm` | C++ `RtcmController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Rtcm)`+`QML_SINGLETON`） | main.cpp 构造时传入 `ConnectionController*` 并接 `rawDataReceived`。用 `protocol/Rtcm3Parser` 解析，100 ms 批量刷新，帧流水上限 5000。模型（`QAbstractItemModel*`）：frames（sequence,time,message,name,length,crcOk,sync,summary）、messages（message,name,count,ratio,frequency,lastTime,crcErrors,sync,summary）、details（扁平树：isGroup,field,value）。属性：summary（5 项 {title,value}）、statusText、detailTitle、detailSubtitle、autoFollow。方法：clear、selectFrame、selectMessage、copyRows(kind,rows)（0 帧/1 消息/2 详情，制表符分隔写剪贴板）。信号：framesAppended |
| `Updater` | C++ `UpdateManager`（`src/update`，`QML_NAMED_ELEMENT(Updater)`+`QML_SINGLETON`） | main.cpp 在引擎前创建，加载完成后 `checkForUpdates()`（仅 MSI 安装目录内生效）。属性：confirmVisible、confirmText、progressVisible、progressValue（-1 为不确定进度）、progressText。方法：acceptUpdate、skipVersion、remindLater、cancelDownload。信号：confirmChanged、progressChanged、errorOccurred(title,text)。界面在 `controls/UpdateDialogs.qml`（Main.qml 末尾覆盖整窗） |

### Theme 令牌（Fluent，暗 / 亮）

background `#202020/#F9F9F9`，layer `#272727/#FFFFFF`，page `#202020/#F3F3F3`，
text `#F3F3F3/#1B1B1B`，subtext `#B8B8B8/#5C5C5C`，faint `#8A8A8A/#7A7A7A`，
hover `#292929/#F1F1F1`，selection `#383838/#E3E3E3`，
cardFill `#2B2B2B/#FBFBFB`，cardBorder `#1D1D1D/#E5E5E5`，
control `#373737/#FFFFFF`，controlBorder `#444444/#D5D5D5`，
menuBackground `#2C2C2C/#F9F9F9`，menuHover `#3A3A3A/#ECECEC`，
danger `#FF99A4/#C42B1C`，dangerFill `#C42B1C`，success `#6CCB5F/#0F7B0F`，caution `#FCE100/#9D5D00`，
accentText `#FFFFFF`，closeHover `#C42B1C`，closePressed `#C84031`。
accent：暗色 `Qt.lighter(SystemTheme.accent, 1.55)`，亮色原值；accentFill（按钮填充，白字）：暗色取 `SystemTheme.accent` 原值，亮色 `Qt.darker(SystemTheme.accent, 1.1)`。
圆角：card 6、largeCard 8、control 4、smallControl 3、menu 8、menuItem 4、row 6。
字号：caption 13、body 14、bodyStrong 14(DemiBold)、subtitle 20、title 28；字体 "Segoe UI Variable Text","Microsoft YaHei UI"。
尺寸：titleBarHeight 32、captionButtonWidth 46、navWidth 220、navCompactWidth 48、navItemHeight 36、controlHeight 32、rowInset 6。
动画：animFast 100、animMove 200（ms）。
Mica 生效时（`Theme.mica`）：page/background 透明；cardFill `#0DFFFFFF/#80FFFFFF`，cardBorder `#19000000/#0F000000`，hover `#0FFFFFFF/#0A000000`，selection `#15FFFFFF/#12000000`（参照 WinUI Mica 配色）；导航分隔线隐藏。

## 窗口框架 `WindowFrame`（src/platform）

- `QML_ELEMENT`，`Main.qml` 里 `WindowFrame { window: root; dark: Theme.dark; mica: Theme.mica }`；仅 Windows 实现。
- 窗口**不用** `Qt.FramelessWindowHint`（WS_POPUP 窗口不接受 DWM 系统背景），而是普通窗口 + `WM_NCCALCSIZE` 返回 0 去掉非客户区（最大化时按 `SM_CXSIZEFRAME+SM_CXPADDEDBORDER` 内缩）；样式补 `WS_THICKFRAME|WS_CAPTION|最大/最小化`，去掉 `WS_SYSMENU`（否则 DWM 在扩展区重画系统标题按钮）。
- 样式在窗口 `Show`/`PlatformSurface` 事件时应用（原生窗口此时才存在）；原生事件过滤器里先判断 `handle()`，不能调用 `winId()` 提前创建窗口（会让 CreateWindowEx 重入失败）。
- Mica：`DwmExtendFrameIntoClientArea(-1)` + `DWMWA_SYSTEMBACKDROP_TYPE=4`（Mica Alt，与 Ela 一致），关闭 Qt 对透明窗口开启的 blur-behind；QML 窗口 `color` 为透明，不需要 `setDefaultAlphaBuffer`。不支持时（< 22621）退化为纯色，`DWMWA_SYSTEMBACKDROP_TYPE=1`。
- 非 Mica：边距 1，仅保留阴影；`DWMWA_USE_IMMERSIVE_DARK_MODE` 随 `dark`。
- `WM_NCHITTEST`：边缘 6 逻辑像素为缩放区；`addHandle(item)` 区域返回 `HTCAPTION`，`addExclude(item)` 区域（标题栏按钮）返回 `HTCLIENT`。`maximizeButton` 预留给 Win11 贴靠布局（HTMAXBUTTON），当前未用。
- 已知偏差：Qt 仍按标准边框计算 frameMargins，初始窗口比设定尺寸大一圈边框。

## 页面与后端对应

| 页面 | QML | C++ 后端 |
|---|---|---|
| 串口监视 | `pages/MonitorPage.qml`、`controls/ConnectionBar.qml`、`controls/BleCharacteristicPopup.qml`、`controls/TrafficView.qml`、`controls/TrafficSearchPanel.qml`、`controls/ToolToggle.qml`、`controls/SingleSendPanel.qml`、`controls/MultiSendPanel.qml`、`controls/ProtocolPanel.qml` | `Connection`、`Traffic`、`Transmit`、`Protocol` |
| RTCM3 解析 | `pages/RtcmPage.qml`、`controls/DataTable.qml` | `Rtcm` |
| 设置 | `pages/SettingsPage.qml` | `SystemTheme` |
| 关于 | `pages/AboutPage.qml` | `Qt.application.version` |

## 设置键（QSettings，组织 CommunicationAnalyzer）

应用名必须是 `CommunicationAnalyzer`（显示名 `通讯协议分析仪` 用 `setApplicationDisplayName`），默认 `QSettings` 与 QML `Settings` 才会落到旧版本的存储位置。

沿用旧键以保持用户配置；新增：`appearance/themeMode`、`appearance/mica`、`window/navCompact`、`layout/sidePanelPage`、`layout/sidePanelWidth`。

## 控件约定

- `ToolToggle` 是受控按钮：`checked` 绑定后端状态，`onClicked` 只改后端，不设 `checkable`（否则内置切换会打断绑定）。
- `Segmented` 各段按文字自然宽度占比分配实际宽度，空间不足时等比缩小并省略文字；`fontSize` 可调（侧栏用 caption）。
- `HoverTip` 基于 `T.ToolTip` 弹层，挂在 target 下方；target 可以是有 `hovered` 的控件，或开启 `hoverEnabled` 的 MouseArea（用 `containsMouse`）。
- `DataTable`：通用表格（表头 + ListView），列定义 `[{title, role, width, format?, dangerWhen?}]`，width 为 -1 的列平分剩余宽度，窄时横向滚动；信号 rowClicked/copyRequested（Ctrl+C）。
- 文字用 `QQuickWindow::NativeTextRendering`（main.cpp），默认距离场渲染在 100% 缩放下发虚。
- Qt 6.6 的 QML `font` 没有 `families`，`font.family` 也不能写逗号列表；等宽显示用 `"Consolas"`，中文靠系统字体回退。
