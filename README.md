# CommunicationAnalyzer

基于 Qt 6.6.3、Qt Quick（QML）和 Qt Serial Port 的通讯分析工具，界面为自绘 Fluent 风格，支持浅色/深色与 Windows 11 Mica 背景。

## 环境

- Qt 6.6.3 MSVC 2019 64-bit（`msvc2019_64`），附加模块 Qt Serial Port、Qt Connectivity（BLE 需要 Qt Bluetooth，Windows 上只有 MSVC 套件提供）
- Visual Studio 2022 生成工具（MSVC v143）
- CMake 3.21+
- Ninja

## 获取源码

```powershell
git clone <repository-url>
```

## 编译

在 VS Code 中选择 `Release`，然后依次执行：

1. `CMake: Configure`
2. `CMake: Build`
3. `CMake: Build Target` -> `install`

命令行方式（在 x64 Native Tools 命令提示符中，或先执行 `vcvars64.bat`）：

```powershell
cmake -S . -B build/Release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/Release --parallel
cmake --install build/Release
```

构建成功后会自动启动刚生成的程序。若不需要自动启动，可在配置时关闭：

```powershell
cmake -S . -B build/Release -DCOMMUNICATION_ANALYZER_RUN_AFTER_BUILD=OFF
```

安装后的程序：

```text
Install/CommunicationAnalyzer/CommunicationAnalyzer.exe
```

界面全部由 `src/qml/` 下的 QML 实现，不依赖第三方 UI 库；架构与代码地图见 `docs/ARCH.md`。
