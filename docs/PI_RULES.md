# 项目固定约束

- 源文件编码 UTF-8（无 BOM），换行 CRLF；新文件同样使用 CRLF。
- C++17；函数定义前使用项目已有的中文函数头注释块（函数名称/入口参数/出口参数/函数功能），参照 `src/communication/SerialController.cpp`。
- QML 文件头一行中文注释说明用途；颜色、圆角、字号只取 `Theme` 令牌，不硬编码。
- 架构与代码地图见 `docs/ARCH.md`；新增/删除文件时同步更新其中对应条目。
- 本机 Qt 6.6.3 MinGW 没有 Qt Bluetooth，`COMMUNICATION_ANALYZER_HAS_BLE` 分支本地不编译；改动其中代码时须逐行核对可编译性（CI 用 MSVC 编译）。
- 编译（PowerShell，在项目根目录）：

```powershell
$env:Path = "C:\Users\51385\Qt\Tools\mingw1120_64\bin;C:\Users\51385\Qt\Tools\Ninja;C:\Users\51385\Qt\6.6.3\mingw_64\bin;" + $env:Path
C:\Users\51385\Qt\Tools\CMake_64\bin\cmake.exe -S . -B build/Release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Users/51385/Qt/6.6.3/mingw_64 -DCOMMUNICATION_ANALYZER_RUN_AFTER_BUILD=OFF
C:\Users\51385\Qt\Tools\CMake_64\bin\cmake.exe --build build/Release
```

- QML 静态检查：`cmake --build build/Release --target CommunicationAnalyzer_qmllint`，不得有 error。
- 冒烟运行：设 `$env:QT_FORCE_STDERR_LOGGING=1` 后启动 `build/Release/bin/CommunicationAnalyzer.exe`（stderr 直接捕获，不写入项目目录），5 秒后结束进程，输出中不得有 QML 加载错误/TypeError/ReferenceError。
