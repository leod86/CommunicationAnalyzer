# 压力与稳定性测试

压力测试由程序内置的注入器 `StressRunner`（`src/stress/`）完成：在真实界面上持续注入合成收发数据与 RTCM3 帧、反复操作各功能，每秒记录资源占用与事件循环延迟。注入器只在压力测试构建中编译，正式版本不包含。

## 构建

在已加载 MSVC 环境（`vcvars64.bat`）的命令行中：

```bat
cmake -S . -B build/Stress -G Ninja -DCMAKE_BUILD_TYPE=Release -DCOMMUNICATION_ANALYZER_STRESS=ON -DCOMMUNICATION_ANALYZER_RUN_AFTER_BUILD=OFF -DCMAKE_PREFIX_PATH=C:/Users/51385/Qt/6.6.3/msvc2019_64
cmake --build build/Stress
```

## 运行

由环境变量控制，设置了 `CA_STRESS` 才进入压力模式；压力模式的设置保存在独立的注册表分组 `CommunicationAnalyzer-Stress`，不影响正式程序的配置。

| 变量 | 含义 |
|---|---|
| `CA_STRESS` | 场景：`all`（traffic→flood→rtcm→protocol→ui）、`traffic`、`flood`、`rtcm`、`protocol`、`ui`、`soak`、`idle`（不注入，作空闲基线） |
| `CA_STRESS_SECONDS` | 每个阶段时长（秒），soak 为总时长；默认 60 / 600 |
| `CA_STRESS_OUT` | 输出目录；默认 `%TEMP%/ca-stress/<时间>` |

```powershell
$env:CA_STRESS = "all"; $env:CA_STRESS_SECONDS = "30"; $env:CA_STRESS_OUT = "$env:TEMP\ca-stress\run1"
$env:QML_IMPORT_PATH = "$PWD\build\Stress\qml"
.\build\Stress\bin\CommunicationAnalyzer.exe
```

结束时 stderr 打印 `STRESS PASS` / `STRESS FAIL`，退出码 0 / 1。输出目录内：

- `summary.txt`：各阶段时长、注入量、峰值/结束内存、最大/P99 延迟、警告数与结论；
- `metrics.csv`：每秒的工作集、私有内存、句柄、GDI/USER 对象、CPU、最大延迟、累计注入字节；
- `messages.log`：全部 Qt 消息；
- `logs/`：traffic 阶段写出的收发日志。

## 场景

| 场景 | 内容 |
|---|---|
| traffic | 接收 100 行/秒、发送 20 行/秒（32~256 字节可打印文本），每 5 秒随机切换显示模式/时间/UTF-8/RX/TX，每 7 秒切换暂停滚动，每 3 秒更换搜索关键字，同时写日志 |
| flood | 每秒 50 块 4 KB 随机二进制（200 KB/s，约 2 Mbps 串口满载），HEX 显示 |
| rtcm | 每秒 200 帧 RTCM3（1005/1074/1077/1084/1094/1124/1230，2% 坏 CRC、1% 垃圾字节，随机切块），同时进入 RTCM 解析与收发记录，随机选帧/选消息，每 20 秒清空 |
| protocol | traffic 的收发量 + 每 2 秒随机修改协议着色配置 |
| ui | 低速接收 + 页面切换、主题切换、面板停靠/折叠/尺寸、提示条与提示位置 |
| soak | traffic/rtcm/protocol/ui 每 30 秒轮换 |

注入按速率计算（16 ms 节拍内补足应执行次数），不受 Windows 定时器精度影响；处理不过来时注入量会低于目标，可从 `injected_bytes` 看出。

## 判定

- 每阶段 P99 事件循环延迟（10 ms 探测定时器的迟到）≤ 200 ms；
- 无 critical 消息、无 QML 错误类警告（二进制数据按 UTF-8 显示时的字体回退提示只写日志，不计入警告数）；
- traffic 阶段日志非空；
- soak：后 20% 时间的平均私有内存与 20%~40% 区间相比，同时增长超过 15% 和 30 MB 判为失败。
  各项上限（记录 10000 条/32 MB、文档 20000 块/4M 字符、RTCM 列表）要运行约 10 分钟才填满，soak 至少跑 30 分钟才有判定意义。

## 最近结果（Qt 6.6.3，Release）

MSVC 构建，all 每阶段 20 秒：全部 PASS，最大延迟 ≤ 202 ms，警告 0 条。下表与 soak 为此前 MinGW 构建的结果。

| 阶段 | 时长 s | 注入 MB | 峰值私有 MB | 结束私有 MB | P99 延迟 ms |
|---|---|---|---|---|---|
| traffic | 30 | 0.50 | 174 | 145 | 18 |
| flood | 30 | 5.86 | 209 | 142 | 21 |
| rtcm | 30 | 0.96 | 201 | 202 | 7 |
| protocol | 30 | 0.50 | 203 | 185 | 5 |
| ui | 30 | 0.08 | 220 | 201 | 31 |

soak 30 分钟（traffic/rtcm/protocol/ui 轮换）：注入 29.50 MB，私有内存峰值 272 MB、结束 251 MB（10 分钟后稳定在 240~265 MB），句柄稳定在 900~1020，P99 延迟 43 ms，最大 1206 ms，警告 26 条，PASS。

注意事项：

- 锁屏时 OpenGL 交换缓冲（SwapBuffers）偶尔阻塞约 550 ms，渲染线程卡住会让主线程在下一帧同步时等待，表现为周期性的 500~600 ms 延迟尖峰；与程序逻辑无关，比较延迟数据时应在解锁、窗口可见的状态下运行。
- 切换显示选项（模式/时间/UTF-8/RX/TX/主题/协议着色）会重绘末尾 5000 块/1M 字符以内的记录，单次约 50~300 ms；同一轮事件内的多次切换合并为一次重绘。
