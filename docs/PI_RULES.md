# 项目固定约束

- 源文件编码 UTF-8（无 BOM），换行 CRLF；新文件同样使用 CRLF。
- C++17；函数定义前使用项目已有的中文函数头注释块（函数名称/入口参数/出口参数/函数功能），参照 `src/communication/SerialController.cpp`。
- QML 文件头一行中文注释说明用途；颜色、圆角、字号只取 `Theme` 令牌，不硬编码。
- 架构与代码地图见 `docs/ARCH.md`；新增/删除文件时同步更新其中对应条目。
- 本机与 CI 一致，用 Qt 6.6.3 MSVC（`msvc2019_64`，含 Qt Bluetooth）和 VS 2022 生成工具编译，BLE 分支本地也会编译。
- 编译（cmd，在项目根目录，先加载 MSVC 环境）：

```bat
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
set PATH=C:\Users\51385\Qt\Tools\CMake_64\bin;C:\Users\51385\Qt\Tools\Ninja;C:\Users\51385\Qt\6.6.3\msvc2019_64\bin;%PATH%
cmake -S . -B build/Release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Users/51385/Qt/6.6.3/msvc2019_64 -DCOMMUNICATION_ANALYZER_REQUIRE_BLE=ON -DCOMMUNICATION_ANALYZER_RUN_AFTER_BUILD=OFF
cmake --build build/Release
```

- QML 静态检查：`cmake --build build/Release --target CommunicationAnalyzer_qmllint`，不得有 error。
- 冒烟运行：设 `$env:QT_FORCE_STDERR_LOGGING=1` 后启动 `build/Release/bin/CommunicationAnalyzer.exe`（stderr 直接捕获，不写入项目目录），5 秒后结束进程，输出中不得有 QML 加载错误/TypeError/ReferenceError。
