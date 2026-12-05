#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

#include "update/UpdateManager.h"
#include "viewmodels/ConnectionController.h"
#include "viewmodels/ProtocolController.h"
#include "viewmodels/RtcmController.h"
#include "viewmodels/TrafficController.h"
#include "viewmodels/TransmitController.h"

#ifdef COMMUNICATION_ANALYZER_STRESS
#include "stress/StressRunner.h"
#endif

/*****************************************************
函数名称：int main(int argc, char *argv[])
入口参数：argc为参数数量，argv为参数列表
出口参数：应用程序退出码
函数功能：创建 QML 界面外壳并启动通讯分析程序
*****************************************************/
int main(int argc, char* argv[])
{
    // 文字改用系统原生渲染（GDI/DirectWrite 提示与 ClearType），默认的距离场渲染在 100% 缩放下发虚。
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);
    // 场景图用 OpenGL：D3D11 交换链在 DWM 系统背景（Mica 等）上会留下一块不透明区域，背景显示不全。
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    QGuiApplication application(argc, argv);
    // 应用名决定 QSettings 存储位置，沿用旧版本的 CommunicationAnalyzer/CommunicationAnalyzer，保留用户配置。
    QCoreApplication::setApplicationName(QStringLiteral("CommunicationAnalyzer"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("通讯协议分析仪"));
    QCoreApplication::setOrganizationName(QStringLiteral("CommunicationAnalyzer"));
    QCoreApplication::setApplicationVersion(QStringLiteral(COMMUNICATION_ANALYZER_VERSION));
#ifdef COMMUNICATION_ANALYZER_STRESS
    // 压力测试时改用独立的设置分组，避免改动正式程序的注册表设置。
    const bool stressMode = !qEnvironmentVariableIsEmpty("CA_STRESS");
    if (stressMode)
    {
        QCoreApplication::setApplicationName(QStringLiteral("CommunicationAnalyzer-Stress"));
    }
#endif

    // 控件基础样式固定为 Basic，外观全部由 Theme 令牌和自绘控件决定。
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    // 连接控制单例在创建 QML 引擎前构造，QML 单例取同一实例。
    ConnectionController connectionController(&application);

    // 收发记录单例同样提前构造，并把通道收发数据交给它显示。
    TrafficController trafficController(&application);
    QObject::connect(&connectionController, &ConnectionController::dataReceived,
                     &trafficController, &TrafficController::appendReceived);
    QObject::connect(&connectionController, &ConnectionController::dataSent,
                     &trafficController, &TrafficController::appendSent);

    // 发送单例提前构造并把连接控制器交给它，QML 单例取同一实例。
    TransmitController transmitController(&connectionController, &application);

    // 协议解析单例提前构造并把收发记录控制器交给它，用于按字段着色。
    ProtocolController protocolController(&trafficController, &application);

    // RTCM3 解析单例提前构造，串口原始字节交给它做帧同步与解码。
    RtcmController rtcmController(&connectionController, &application);
    QObject::connect(&connectionController, &ConnectionController::rawDataReceived,
                     &rtcmController, &RtcmController::appendRawData);

    // 更新管理单例提前构造，QML 据其属性与信号显示确认、进度与失败对话框。
    UpdateManager updateManager(&application);

    // 加载 QML 模块 App 的入口窗口 Main.qml。
    QQmlApplicationEngine engine;
    engine.loadFromModule("App", "Main");
    if (engine.rootObjects().isEmpty())
    {
        return -1;
    }

    // 界面显示后检查更新，避免网络请求阻塞程序首帧。
#ifdef COMMUNICATION_ANALYZER_STRESS
    // 压力测试：启动注入器，跳过更新检查。
    if (stressMode)
    {
        auto* stressRunner = new StressRunner(&engine, &connectionController, &trafficController,
                                              &protocolController, &rtcmController, &application);
        stressRunner->start();
        return application.exec();
    }
#endif

    QTimer::singleShot(0, &updateManager, [&updateManager]() {
        updateManager.checkForUpdates();
    });

    return application.exec();
}
