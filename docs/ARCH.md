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
- `ChoiceBox` 鼠标停留 250 ms 自动展开，离开框和弹出层 350 ms 后收起；在框内收起后需移出再移入才会再次自动展开。
- `ChoiceBox` 禁用滚轮（`wheelEnabled: false`）；绑定 `currentIndex: count > 0 ? indexOfValue(x) : -1`，否则模型就绪前求值得到 -1 且不再更新。
- 控件一律基于 `QtQuick.Templates as T` 自绘，颜色/尺寸只取 `Theme` 令牌，禁止在页面里硬编码颜色。
- 页面顺序（`Main.qml` 中 `StackLayout` 下标）：0 串口监视、1 RTCM3 解析；底部：2 设置、3 关于。

### 单例

| 名称 | 类型 | 要点 |
|---|---|---|
| `SystemTheme` | C++ `QML_SINGLETON` | 与旧版设置页同一组键：`theme`（0 浅色/1 深色，`appearance/theme`）、`dark`、`windowDisplayMode`（0 Normal/1 ElaMica/2 Mica/3 Mica-Alt/4 Acrylic/5 Dwm-Blur，`appearance/windowDisplayMode`）、`navigationMode`（0 自动/1 最小/2 紧凑/3 展开，`appearance/navigationMode`）、`stackSwitchMode`（0 无/1 弹出/2 缩放/3 翻转/4 模糊，默认 1，`appearance/stackSwitchMode`）、`iconFont`（打包的 ElaAwesome 图标字体）、`windowsBuild` |
| `Theme` | `Theme.qml` singleton | 配色与尺寸逐项取自 ElaWidgetTools（ElaThemePrivate 色表），随 `SystemTheme.dark` 切换，见下节 |
| `Icons` | `Icons.qml` singleton | ElaAwesome 图标码点常量（字符串，如 trashCan ``） |
| `Connection` | C++ `ConnectionController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Connection)`+`QML_SINGLETON`） | main.cpp 在引擎前创建唯一实例，`create()` 返回它（CppOwnership）。内部持有 `SerialController`/`BleController` 并完成全部连线。属性：transport、bleAvailable、ports[{id,text,tip}]、currentPortId、baudRate(s)、dataBits/parity/stopBits(+Options[{text,value}])、frameTimeout、connected、bleScanning、statusText、holdPortList（端口下拉展开时挂起 BLE 列表刷新）、bleCharacteristics。方法：refresh、toggleConnection、send、setBleRx、setBleTx。信号：notify(kind,title,text)、dataReceived、dataSent、rawDataReceived、bleCharacteristicPanelRequested |
| `Traffic` | C++ `TrafficController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Traffic)`+`QML_SINGLETON`） | main.cpp 在引擎前创建并连到 `Connection.dataReceived/dataSent`。`TrafficView` 用 `attachDocument(textEdit.textDocument)` 交出文档，控制器用 QTextCursor 追加（记录上限 10000 条/32 MB，文档 20000 块/16M 字符）。属性：displayMode（0 文本/1 HEX/2 HEX 对照）、showTime、utf8、showRx、showTx、fontSize、pauseScroll、logging、transferText、selectionText、empty、searchQuery（150 ms 防抖）、searchResults[{blockId,text}]、dark、textColor。方法：clear、startLog(folder)、stopLog、logDirectory、updateSelection、blockPosition、directionTags(from,to)（范围内 [RX]/[TX] 标签 {position,length,received}，供视图画圆角徽标）、rerender。信号：notify、appended、rerendered。每帧文档块用 `QTextBlock::userState` 存稳定编号供搜索定位；`setByteColorProvider` 预留给协议着色 |
| `Transmit` | C++ `TransmitController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Transmit)`+`QML_SINGLETON`） | main.cpp 构造时传入 `ConnectionController*`，经 `send()` 发出。属性：textInput/hexInput（互相同步）、hexMode、checksum（0 none/1 XOR8/2 SUM8/3 CRC16）+checksumOptions、suffix（0 无/1 \n/2 \r\n/3 \r）+suffixOptions、interval（10~600000）、continuous、canSend、quickItems（50 项 {mode,content,valid}）。方法：send、setContinuous、setQuickItem（不发 quickItemsChanged，避免列表重建丢焦点）、quickItem(i)（行创建时读最新值）、sendQuick。信号：notify。设置键沿用旧版 transmit/*、quickSend/<i>/* |
| `Protocol` | C++ `ProtocolController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Protocol)`+`QML_SINGLETON`） | main.cpp 构造时传入 `TrafficController*`。属性：configNames、activeIndex（-1 不启用）、fields（当前配置 [{name,hex,length,lengthEditable,color}]）。方法：addConfig、removeActiveConfig、addField、removeField、setFieldName/Hex/Length/Color。文字编辑不发 fieldsChanged，hex 改动导致长度变化时发 fieldChanged(i)；任何变化都保存（protocol/configs JSON、protocol/activeIndex，与旧版兼容），并通过 `Traffic.setByteColorProvider` 着色，120 ms 防抖后 rerender |
| `Rtcm` | C++ `RtcmController`（`src/viewmodels`，`QML_NAMED_ELEMENT(Rtcm)`+`QML_SINGLETON`） | main.cpp 构造时传入 `ConnectionController*` 并接 `rawDataReceived`。用 `protocol/Rtcm3Parser` 解析，100 ms 批量刷新，帧流水上限 5000。模型（`QAbstractItemModel*`）：frames（sequence,time,message,name,length,crcOk,sync,summary）、messages（message,name,count,ratio,frequency,lastTime,crcErrors,sync,summary）、details（扁平树：isGroup,field,value）。属性：summary（5 项 {title,value}）、statusText、detailTitle、detailSubtitle、autoFollow。方法：clear、selectFrame、selectMessage、copyRows(kind,rows)（0 帧/1 消息/2 详情，制表符分隔写剪贴板）。信号：framesAppended |
| `Updater` | C++ `UpdateManager`（`src/update`，`QML_NAMED_ELEMENT(Updater)`+`QML_SINGLETON`） | main.cpp 在引擎前创建，加载完成后 `checkForUpdates()`（仅 MSI 安装目录内生效）。属性：confirmVisible、confirmText、progressVisible、progressValue（-1 为不确定进度）、progressText。方法：acceptUpdate、skipVersion、remindLater、cancelDownload。信号：confirmChanged、progressChanged、errorOccurred(title,text)。界面在 `controls/UpdateDialogs.qml`（Main.qml 末尾覆盖整窗） |

### Theme 令牌（Ela 色表）

- 令牌名沿用 Ela 主题色名（primaryNormal、windowBase、windowCentralStackBase、popupBase/Border、basicText、basicBorder、basicBaseAlpha、basicBaseDeep(Alpha)、basicHemline、basicAlternating、basicSelectedAlpha、basicHoverAlpha、basicBaseLine 等），亮/暗两值直接抄自 ElaThemePrivate；旧 Fluent 名（cardFill、controlBorder、accent…）保留为这些令牌的别名。
- `transparentWindow`：除 Normal 外窗口底色透明，由系统背景或 ElaMica 图片（`assets/MicaLight/Dark.png`，按屏幕位置截取）绘制。
- 尺寸：titleBarHeight 45、captionButton 40x30、navWidth 300、navCompactWidth 42、navItemHeight 40；字号 fontButton 15、fontSubtitle 18；字体 "Microsoft YaHei"。
- 数值类参数（圆角、边距、内缩）写在各控件内，注释注明对应的 Ela 控件。

## 窗口框架 `WindowFrame`（src/platform）

- `QML_ELEMENT`，`Main.qml` 里 `WindowFrame { window; dark; backdrop: SystemTheme.windowDisplayMode; topMost; maximizeButton }`；仅 Windows 实现。
- 窗口**不用** `Qt.FramelessWindowHint`（WS_POPUP 窗口不接受 DWM 系统背景），而是普通窗口去掉非客户区；样式补 `WS_THICKFRAME|WS_CAPTION|最大/最小化`，去掉 `WS_SYSMENU`。
- `WM_NCCALCSIZE` 同 Ela：先交给 `DefWindowProcW`，再恢复顶边（保留左右下的不可见缩放边框）；最大化时顶边加 `SM_CYSIZEFRAME+SM_CXPADDEDBORDER`。
- `WM_NCHITTEST`：按客户区判断边缘（左右下在客户区外即缩放区，顶边 6 逻辑像素）；`addHandle(item)` 区域返回 `HTCAPTION`，`addExclude(item)` 区域返回 `HTCLIENT`；`maximizeButton` 已从标题栏传入，预留给 Win11 贴靠布局（HTMAXBUTTON），命中测试尚未使用。
- 样式在窗口 `Show`/`PlatformSurface` 事件时应用；原生事件过滤器里先判断 `handle()`，不能调用 `winId()`。
- `backdrop`：Mica/Mica-Alt/Acrylic 整窗扩展边框（-1）+ `DWMWA_SYSTEMBACKDROP_TYPE` 2/4/3；Dwm-Blur 扩展顶边 1 像素 + `SetWindowCompositionAttribute` 模糊；Normal/ElaMica 扩展 1 像素保留阴影。关闭 Qt 的 blur-behind 与 `WS_EX_LAYERED`。
- `topMost`：`SetWindowPos(HWND_TOPMOST/NOTOPMOST)`，不改 Qt 窗口标志。

## 主窗口布局（Main.qml，仿 ElaWindow）

- 标题栏 45（后退/前进/导航开关、置顶在最小化左侧）→ 左侧 `NavRail`（展开 236 / 紧凑 60，项左右内缩 12）+ 中央页面区；`ConnectionBar`（32 高，仅串口监视/RTCM 页显示）位于页面区顶部，与页面内容（边距 12）左对齐。
- 串口监视页自上而下：显示工具栏 → 收发记录（透明底）与功能面板（自绘停靠布局 `dockArea`，非 SplitView：收发记录占满面板以外空间，面板尺寸夹在最小尺寸与“区域 − 收发记录最小尺寸”之间，最小宽度按 Pivot 与两个按钮计算、最小高度按单条发送面板内容计算，避免控件重叠；`SplitGrip` 手柄拖动；Pivot 切换单条发送/多字符串发送/报文搜索/协议解析；面板右上角按钮折叠（只留底部标签条，点标签展开）及在底部/右侧之间切换，状态存 `layout/sidePanelCollapsed`、`layout/sidePanelRight`、`layout/bottomPanelHeight`、`layout/sidePanelWidth`）→ 单行状态栏。连接栏、显示工具栏、单条发送第二行均为 Flow，窗口变窄时换行不截断。
- 发送历史：`SendHistory.qml` 单例（文本/HEX 各 50 条，存 `sendHistory/text`、`sendHistory/hex`），单条发送与多字符串发送都会记录；`HistoryInputBox` 输入时匹配弹出，可逐条删除。
- 信息栏提示在页面区左上角自上而下排列。
- 更新：`Updater.checkManually()`（关于页“检查更新”按钮）忽略已跳过版本，结果经 `notice` 信号显示在信息栏；`checking` 属性表示检查中。
- 中央页面区：同 Win顺，页面直接铺在窗口背景上，不画外框。
- 界面细节对齐 Win顺 设置窗口（紧凑档尺寸，配色沿用本程序 Theme）：正文 14、页标题 24 粗体、说明 12；控件高 32、圆角 4、1px 描边；导航项高 36、圆角 6，选中为主题色淡染底 + 左缘 3x16 竖条。
- `SettingsSection` / `SettingRow`：分区标题（16px 主色图标 + 粗体标题）+ 圆角 6 卡片，行内缩 18、上下 14、行间 1px 分隔线；设置页、关于页用它排版。
- `Segmented`：圆角 8 轨道、段高 28，当前段为白底描边块（主题模式、导航栏模式、切换动画）。
- `ToggleSwitch`：左侧“开/关”文字 + 40x20 胶囊开关。
- 导航形态：自动模式按宽度 ≥850 展开 / ≥550 紧凑 / 其余最小；标题栏导航按钮在展开与紧凑间临时切换，最小模式弹出悬浮导航。页面切换动画按 `stackSwitchMode`，标题栏前进/后退维护页面历史。
- 提示：`InfoBar` 宿主覆盖页面区，`notify(kind,title,text,timeout)` 从左下角滑入堆叠（仿 ElaMessageBar：高 60、间距 15、边距 20、350ms 滑入、2px 倒计时条、300ms 淡出），Connection/Traffic/Transmit 的 notify 都转发到它。

## 页面与后端对应

| 页面 | QML | C++ 后端 |
|---|---|---|
| 串口监视 | `pages/MonitorPage.qml`、`controls/ConnectionBar.qml`、`controls/BleCharacteristicPopup.qml`、`controls/TrafficView.qml`、`controls/TrafficSearchPanel.qml`、`controls/ToolToggle.qml`、`controls/SingleSendPanel.qml`、`controls/MultiSendPanel.qml`、`controls/ProtocolPanel.qml`、`controls/SplitGrip.qml` | `Connection`、`Traffic`、`Transmit`、`Protocol` |
| RTCM3 解析 | `pages/RtcmPage.qml`、`controls/DataTable.qml` | `Rtcm` |
| 设置 | `pages/SettingsPage.qml` | `SystemTheme` |
| 关于 | `pages/AboutPage.qml` | `Qt.application.version` |

## 设置键（QSettings，组织 CommunicationAnalyzer）

应用名必须是 `CommunicationAnalyzer`（显示名 `通讯协议分析仪` 用 `setApplicationDisplayName`），默认 `QSettings` 与 QML `Settings` 才会落到旧版本的存储位置。

沿用旧键以保持用户配置（外观四项与旧设置页同键）；新增：`window/alwaysOnTop`、`layout/sidePanelPage`、`layout/bottomPanelHeight`。

## 控件约定

- `ToolToggle` 是受控按钮：`checked` 绑定后端状态，`onClicked` 只改后端，不设 `checkable`（否则内置切换会打断绑定）。
- `Pivot`：仿 Win顺 PageTabs（高 36，标签宽 = 粗体文字宽 + 24，首项左让 12；当前项粗体，下方 16x3 主色胶囊滑动标记）。
- `ToggleButton`：外观同 FlatButton，`toggled` 时主色填充，为受控状态（连接、连续发送、Send 闪亮 300ms）。
- `ThinScrollBar`：仿 ElaScrollBar 浮动样式，平时隐藏，滚动/悬停淡入，悬停由 3px 展开为 6px。
- `InputBox`：仿 ElaLineEdit，左内边距 11，`clearButtonEnabled` 时非空显示圆形清除按钮，自绘 placeholder。
- `TrafficView`：仿 ElaPlainTextEdit（BasicBorder 圆角 6、BasicBaseAlpha、底部 Hemline，聚焦 2.5px 主题色），默认界面字体按 `Traffic.fontSize` 点数，左上角占位文字；可见区域的 [RX]/[TX] 由 `Traffic.directionTags` 定位后覆盖圆角徽标（RX #15803D、TX #1D4ED8：旧版判断深浅时 Ela 窗口调色板 Base 为透明，始终取深色组颜色）；`Traffic.dark`/`textColor` 由 TrafficView 绑定到主题，切换时重绘已有记录。
- `HoverTip` 基于 `T.ToolTip` 弹层，挂在 target 下方，target 的 `popupVisible` 为真时隐藏；target 可以是有 `hovered` 的控件，或开启 `hoverEnabled` 的 MouseArea（用 `containsMouse`）。
- `DataTable`：通用表格（表头 + ListView），列定义 `[{title, role, width, format?, dangerWhen?}]`，width 为 -1 的列平分剩余宽度，窄时横向滚动；信号 rowClicked/copyRequested（Ctrl+C）。
- 文字用 `QQuickWindow::NativeTextRendering`（main.cpp），默认距离场渲染在 100% 缩放下发虚。
- 场景图固定用 OpenGL（main.cpp `setGraphicsApi`）：D3D11 交换链在 Mica 等 DWM 系统背景上会留下一块不透明区域。
- 串口监视状态栏三段文字 12px 单行，三列等分，空间不足时省略。
- 按文字定宽的控件（ToolToggle、FlatButton、Pivot 标签）把文字宽度向上取整，避免小数宽度逐个累积导致错位。
- Qt 6.6 的 QML `font` 没有 `families`，`font.family` 也不能写逗号列表；中文与界面统一用 "Microsoft YaHei"。
