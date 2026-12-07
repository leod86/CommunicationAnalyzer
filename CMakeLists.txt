cmake_minimum_required(VERSION 3.21)
cmake_policy(SET CMP0087 NEW)

project(CommunicationAnalyzer VERSION 1.3.4 LANGUAGES CXX)

set(COMMUNICATION_ANALYZER_VERSION "${PROJECT_VERSION}" CACHE STRING
    "Three-part version used by the application and the MSI package"
)
set(COMMUNICATION_ANALYZER_UPDATE_REPOSITORY "leod86/CommunicationAnalyzer" CACHE STRING
    "GitHub repository used by the release updater"
)
set(COMMUNICATION_ANALYZER_UPDATE_MIRROR "https://update.iron.de5.net" CACHE STRING
    "R2 mirror base URL used by the release updater"
)

if(NOT COMMUNICATION_ANALYZER_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR
        "COMMUNICATION_ANALYZER_VERSION must contain exactly three numeric parts, for example 1.1.1"
    )
endif()

option(COMMUNICATION_ANALYZER_REQUIRE_BLE
    "Fail configuration when the Qt Bluetooth module required by the BLE channel is missing"
    OFF
)

option(COMMUNICATION_ANALYZER_RUN_AFTER_BUILD
    "Launch CommunicationAnalyzer automatically after a successful build"
    ON
)

# 压力测试注入器：仅测试构建打开，正式构建不包含（用法见 docs/TESTING.md）。
option(COMMUNICATION_ANALYZER_STRESS
    "Build the stress test injector (enabled at run time by the CA_STRESS environment variable)"
    OFF
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
    set(CMAKE_INSTALL_PREFIX "${CMAKE_SOURCE_DIR}/Install" CACHE PATH "Install path" FORCE)
endif()

find_package(QT NAMES Qt6 REQUIRED COMPONENTS Network SerialPort Qml Quick QuickControls2)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Network SerialPort Qml Quick QuickControls2)
# BLE channel is optional: Qt Bluetooth on Windows is only available for MSVC kits.
find_package(Qt${QT_VERSION_MAJOR} QUIET OPTIONAL_COMPONENTS Bluetooth)
qt_policy(SET QTP0001 NEW)
if(NOT TARGET Qt${QT_VERSION_MAJOR}::Bluetooth AND COMMUNICATION_ANALYZER_REQUIRE_BLE)
    message(FATAL_ERROR "Qt Bluetooth module not found, but COMMUNICATION_ANALYZER_REQUIRE_BLE is ON")
endif()

qt_add_executable(CommunicationAnalyzer
    src/main.cpp
    src/communication/BleTypes.h
    src/communication/SerialController.cpp
    src/communication/SerialController.h
    src/platform/SystemTheme.cpp
    src/platform/SystemTheme.h
    src/platform/WindowFrame.cpp
    src/platform/WindowFrame.h
    src/protocol/Rtcm3Parser.cpp
    src/protocol/Rtcm3Parser.h
)

target_include_directories(CommunicationAnalyzer PRIVATE src)

if(TARGET Qt${QT_VERSION_MAJOR}::Bluetooth)
    target_sources(CommunicationAnalyzer PRIVATE
        src/communication/BleController.cpp
        src/communication/BleController.h
    )
    target_link_libraries(CommunicationAnalyzer PRIVATE Qt${QT_VERSION_MAJOR}::Bluetooth)
    target_compile_definitions(CommunicationAnalyzer PRIVATE COMMUNICATION_ANALYZER_HAS_BLE=1)
    message(STATUS "BLE channel: enabled")
else()
    message(STATUS "BLE channel: disabled (Qt Bluetooth module not found)")
endif()

if(COMMUNICATION_ANALYZER_STRESS)
    target_sources(CommunicationAnalyzer PRIVATE
        src/stress/StressRunner.cpp
        src/stress/StressRunner.h
    )
    target_compile_definitions(CommunicationAnalyzer PRIVATE COMMUNICATION_ANALYZER_STRESS=1)
    if(WIN32)
        target_link_libraries(CommunicationAnalyzer PRIVATE psapi)
    endif()
    message(STATUS "Stress test injector: enabled")
endif()

target_link_libraries(CommunicationAnalyzer PRIVATE
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::SerialPort
    Qt${QT_VERSION_MAJOR}::Qml
    Qt${QT_VERSION_MAJOR}::Quick
    # TrafficTextView 用场景图私有文字节点（QQuickTextNode）做原生字形渲染。
    Qt${QT_VERSION_MAJOR}::QuickPrivate
    Qt${QT_VERSION_MAJOR}::QuickControls2
)

if(WIN32)
    target_link_libraries(CommunicationAnalyzer PRIVATE dwmapi)
    # 程序图标（exe、窗口与任务栏）。
    target_sources(CommunicationAnalyzer PRIVATE resources/app.rc)
endif()

target_compile_definitions(CommunicationAnalyzer PRIVATE
    COMMUNICATION_ANALYZER_UPDATE_REPOSITORY="${COMMUNICATION_ANALYZER_UPDATE_REPOSITORY}"
    COMMUNICATION_ANALYZER_UPDATE_MIRROR="${COMMUNICATION_ANALYZER_UPDATE_MIRROR}"
    COMMUNICATION_ANALYZER_VERSION="${COMMUNICATION_ANALYZER_VERSION}"
)

set(APP_QML_FILES
    src/qml/Main.qml
    src/qml/Theme.qml
    src/qml/Icons.qml
    src/qml/SendHistory.qml
    src/qml/UiSettings.qml
    src/qml/controls/BleCharacteristicPopup.qml
    src/qml/controls/BleDeviceBox.qml
    src/qml/controls/CaptionButton.qml
    src/qml/controls/Card.qml
    src/qml/controls/CheckBox.qml
    src/qml/controls/ChoiceBox.qml
    src/qml/controls/ConnectionBar.qml
    src/qml/controls/DataTable.qml
    src/qml/controls/DialogBox.qml
    src/qml/controls/FlatButton.qml
    src/qml/controls/HoverTip.qml
    src/qml/controls/IconButton.qml
    src/qml/controls/InfoBar.qml
    src/qml/controls/InputBox.qml
    src/qml/controls/NavItem.qml
    src/qml/controls/NavRail.qml
    src/qml/controls/Pivot.qml
    src/qml/controls/SplitGrip.qml
    src/qml/controls/Segmented.qml
    src/qml/controls/SettingsSection.qml
    src/qml/controls/ProtocolPanel.qml
    src/qml/controls/SettingRow.qml
    src/qml/controls/HistoryInputBox.qml
    src/qml/controls/MultiSendPanel.qml
    src/qml/controls/SingleSendPanel.qml
    src/qml/controls/ThinScrollBar.qml
    src/qml/controls/TitleBar.qml
    src/qml/controls/ToggleButton.qml
    src/qml/controls/ToggleSwitch.qml
    src/qml/controls/ToolToggle.qml
    src/qml/controls/TrafficSearchPanel.qml
    src/qml/controls/TrafficView.qml
    src/qml/controls/UpdateDialogs.qml
    src/qml/pages/AboutPage.qml
    src/qml/pages/MonitorPage.qml
    src/qml/pages/RtcmPage.qml
    src/qml/pages/SettingsPage.qml
)
# 去掉 src/qml/ 前缀，使 QML 文件在模块资源中按 Main.qml、controls/xxx.qml 存放。
foreach(qml_file IN LISTS APP_QML_FILES)
    string(REPLACE "src/qml/" "" qml_alias "${qml_file}")
    set_source_files_properties(${qml_file} PROPERTIES QT_RESOURCE_ALIAS "${qml_alias}")
endforeach()

# 图标字体与 ElaMica 背景图（取自 ElaWidgetTools，MIT 许可），资源路径为 /qt/qml/App/assets/。
set(APP_QML_ASSETS
    src/qml/assets/ElaAwesome.ttf
    src/qml/assets/MicaDark.png
    src/qml/assets/MicaLight.png
)
foreach(asset_file IN LISTS APP_QML_ASSETS)
    string(REPLACE "src/qml/" "" asset_alias "${asset_file}")
    set_source_files_properties(${asset_file} PROPERTIES QT_RESOURCE_ALIAS "${asset_alias}")
endforeach()

# QML 单例必须在 qt_add_qml_module 处理 QML_FILES 之前声明，qmldir 才会带上 singleton 标记。
set_source_files_properties(
    src/qml/Theme.qml
    src/qml/Icons.qml
    src/qml/SendHistory.qml
    src/qml/UiSettings.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(CommunicationAnalyzer
    URI App
    VERSION 1.0
    # 生成的 qmltypes 需要导入 QtQuick，才能解析 QColor/QQuickItem/QQuickWindow 等类型。
    IMPORTS QtQuick
    QtQuick.Controls
    QML_FILES ${APP_QML_FILES}
    RESOURCES ${APP_QML_ASSETS}
    SOURCES
        src/platform/SystemTheme.cpp
        src/platform/SystemTheme.h
        src/platform/WindowFrame.cpp
        src/platform/WindowFrame.h
        src/update/UpdateManager.cpp
        src/update/UpdateManager.h
        src/viewmodels/ConnectionController.cpp
        src/viewmodels/ConnectionController.h
        src/viewmodels/ProtocolController.cpp
        src/viewmodels/ProtocolController.h
        src/viewmodels/RtcmController.cpp
        src/viewmodels/RtcmController.h
        src/viewmodels/TrafficController.cpp
        src/viewmodels/TrafficController.h
        src/viewmodels/TransmitController.cpp
        src/viewmodels/TransmitController.h
        src/views/TrafficTextView.cpp
        src/views/TrafficTextView.h
)


# qmltyperegistrar 生成的注册代码按头文件名包含 platform、update 与 viewmodels 目录下的类型头文件。
target_include_directories(CommunicationAnalyzer PRIVATE src/platform src/update src/viewmodels src/views)

set_target_properties(CommunicationAnalyzer PROPERTIES
    WIN32_EXECUTABLE TRUE
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

install(TARGETS CommunicationAnalyzer
    RUNTIME DESTINATION CommunicationAnalyzer
)

install(FILES cmake/InstallUpdate.ps1
    DESTINATION CommunicationAnalyzer
)

get_target_property(QMAKE_EXECUTABLE Qt${QT_VERSION_MAJOR}::qmake IMPORTED_LOCATION)
get_filename_component(QT_BIN_DIR "${QMAKE_EXECUTABLE}" DIRECTORY)
find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${QT_BIN_DIR}" REQUIRED)

if(WIN32)
    install(CODE "
        execute_process(
            COMMAND \"${WINDEPLOYQT_EXECUTABLE}\"
                --release
                --compiler-runtime
                --no-system-d3d-compiler
                --no-opengl-sw
                --qmldir \"${CMAKE_SOURCE_DIR}/src/qml\"
                \"\${CMAKE_INSTALL_PREFIX}/CommunicationAnalyzer/$<TARGET_FILE_NAME:CommunicationAnalyzer>\"
            RESULT_VARIABLE DEPLOY_RESULT
        )
        if(NOT DEPLOY_RESULT EQUAL 0)
            message(FATAL_ERROR \"windeployqt failed with code: \${DEPLOY_RESULT}\")
        endif()
    ")
endif()

if(WIN32 AND COMMUNICATION_ANALYZER_RUN_AFTER_BUILD)
    add_custom_command(TARGET CommunicationAnalyzer POST_BUILD
        COMMAND powershell.exe
            -NoProfile
            -NonInteractive
            -ExecutionPolicy Bypass
            -File "${CMAKE_SOURCE_DIR}/cmake/RunAfterBuild.ps1"
            -Executable "$<TARGET_FILE:CommunicationAnalyzer>"
            -QtBinDir "${QT_BIN_DIR}"
        COMMENT "Launching CommunicationAnalyzer after successful build"
        VERBATIM
    )
endif()

set(CPACK_GENERATOR "WIX")
set(CPACK_PACKAGE_NAME "通讯协议分析仪")
set(CPACK_PACKAGE_VENDOR "leod86")
set(CPACK_PACKAGE_VERSION "${COMMUNICATION_ANALYZER_VERSION}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "CommunicationAnalyzer")
set(CPACK_PACKAGE_FILE_NAME "CommunicationAnalyzer-x64")
set(CPACK_PACKAGE_EXECUTABLES "CommunicationAnalyzer" "通讯协议分析仪")
set(CPACK_CREATE_DESKTOP_LINKS "CommunicationAnalyzer")
set(CPACK_WIX_VERSION 3)
set(CPACK_WIX_UPGRADE_GUID "F6E4B037-4441-4097-8FAB-C50C9F8B1168")
set(CPACK_WIX_CULTURES "zh-cn")
set(CPACK_WIX_UI_REF "WixUI_InstallDir")
set(CPACK_WIX_PROGRAM_MENU_FOLDER "通讯协议分析仪")
set(CPACK_WIX_PRODUCT_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.ico")
set(CPACK_WIX_PROPERTY_ARPURLINFOABOUT
    "https://github.com/${COMMUNICATION_ANALYZER_UPDATE_REPOSITORY}"
)
set(CPACK_WIX_PROPERTY_ARPHELPLINK
    "https://github.com/${COMMUNICATION_ANALYZER_UPDATE_REPOSITORY}/issues"
)

include(CPack)
