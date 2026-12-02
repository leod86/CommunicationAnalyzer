#include "app/MainWindow.h"

#include "communication/SerialController.h"
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
#include "communication/BleController.h"
#endif
#include "ElaToolBar.h"
#include "pages/AboutPage.h"
#include "pages/MonitorPage.h"
#include "pages/RtcmPage.h"
#include "pages/SettingPage.h"

/*****************************************************
函数名称：MainWindow::MainWindow(QWidget* parent)
入口参数：parent为父窗口
出口参数：无
函数功能：创建主窗口并初始化通讯监视功能
*****************************************************/
MainWindow::MainWindow(QWidget* parent)
    : ElaWindow(parent)
    , _monitorPage(new MonitorPage(this))
    , _rtcmPage(new RtcmPage(this))
    , _settingPage(new SettingPage(this))
    , _aboutPage(new AboutPage(this))
    , _serialController(new SerialController(this))
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    , _bleController(new BleController(this))
#endif
{
    // 初始化窗口及业务信号连接。
    initializeWindow();
    initializeConnections();

    // 将已保存的断帧时间同步到串口控制器。
    _serialController->setFrameTimeout(_monitorPage->frameTimeout());

    // 首次启动时刷新可用串口。
    _serialController->refreshPorts();

#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    // 同步断帧时间到 BLE 控制器，并在恢复为 BLE 通道时开启自动扫描。
    _bleController->setFrameTimeout(_monitorPage->frameTimeout());
    _bleController->setAutoScan(_monitorPage->transport() == 1);
#endif
}
/*****************************************************
函数名称：MainWindow::~MainWindow()
入口参数：无
出口参数：无
函数功能：释放通讯分析主窗口
*****************************************************/
MainWindow::~MainWindow() = default;

/*****************************************************
函数名称：void MainWindow::initializeWindow()
入口参数：无
出口参数：无
函数功能：配置窗口尺寸、标题和导航页面
*****************************************************/
void MainWindow::initializeWindow()
{
    // 配置主窗口基础属性。
    resize(1000, 650);
    setMinimumSize(520, 360);
    setWindowTitle(QStringLiteral("通讯协议分析仪"));
    setUserInfoCardVisible(false);
    setNavigationBarDisplayMode(ElaNavigationType::Auto);

    // 将串口配置固定在窗口顶部，避免占用通讯页面的垂直空间。
    addToolBar(Qt::TopToolBarArea, _monitorPage->serialToolBar());

    // 注册通讯监视页面和底部设置页面。
    addPageNode(QStringLiteral("串口监视"), _monitorPage, ElaIconType::Table);
    _monitorPageKey = _monitorPage->property("ElaPageKey").toString();
    addPageNode(QStringLiteral("RTCM3 解析"), _rtcmPage, ElaIconType::Satellite);
    _rtcmPageKey = _rtcmPage->property("ElaPageKey").toString();
    addFooterNode(QStringLiteral("设置"), _settingPage, _settingPageKey, 0, ElaIconType::Gear);
    addFooterNode(QStringLiteral("关于"), _aboutPage, _aboutPageKey, 0, ElaIconType::Circle);
    _settingPage->applySavedSettings();
}

/*****************************************************
函数名称：void MainWindow::initializeConnections()
入口参数：无
出口参数：无
函数功能：连接页面命令与串口控制器事件
*****************************************************/
void MainWindow::initializeConnections()
{
    // 将页面操作转发给串口控制器。
    connect(_monitorPage, &MonitorPage::refreshPortsRequested,
            _serialController, &SerialController::refreshPorts);
    connect(_monitorPage, &MonitorPage::openPortRequested,
            _serialController, &SerialController::openPort);
    // 关闭与发送按当前传输方式转发到对应通道。
    connect(_monitorPage, &MonitorPage::closePortRequested, this, [this]() {
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
        if (_monitorPage->transport() == 1)
        {
            _bleController->closeDevice();
            return;
        }
#endif
        _serialController->closePort();
    });
    connect(_monitorPage, &MonitorPage::sendDataRequested, this, [this](const QByteArray& data) {
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
        if (_monitorPage->transport() == 1)
        {
            _bleController->writeData(data);
            return;
        }
#endif
        _serialController->writeData(data);
    });
    connect(_monitorPage, &MonitorPage::frameTimeoutChanged,
            _serialController, &SerialController::setFrameTimeout);

    // 将串口状态和数据反馈到页面。
    connect(_serialController, &SerialController::portsUpdated,
            _monitorPage, &MonitorPage::updatePorts);
    connect(_serialController, &SerialController::connectionStateChanged,
            _monitorPage, &MonitorPage::setConnectionState);
    connect(_serialController, &SerialController::dataReceived,
            _monitorPage, &MonitorPage::appendReceivedData);
    connect(_serialController, &SerialController::dataSent,
            _monitorPage, &MonitorPage::appendSentData);
    connect(_serialController, &SerialController::errorOccurred,
            _monitorPage, &MonitorPage::showError);

    // 将原始字节与连接状态同步到 RTCM3 解析页面。
    connect(_serialController, &SerialController::rawDataReceived,
            _rtcmPage, &RtcmPage::appendRawData);
    connect(_serialController, &SerialController::connectionStateChanged,
            _rtcmPage, &RtcmPage::setConnectionState);

#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    // 连接页面 BLE 操作与 BLE 控制器事件。
    connect(_monitorPage, &MonitorPage::bleScanRequested,
            _bleController, &BleController::startScan);
    connect(_monitorPage, &MonitorPage::bleOpenRequested,
            _bleController, &BleController::openDevice);
    connect(_monitorPage, &MonitorPage::frameTimeoutChanged,
            _bleController, &BleController::setFrameTimeout);
    connect(_bleController, &BleController::portsUpdated,
            _monitorPage, &MonitorPage::updateBleDevices);
    connect(_bleController, &BleController::scanStateChanged,
            _monitorPage, &MonitorPage::setBleScanning);
    connect(_bleController, &BleController::connectionStateChanged,
            _monitorPage, &MonitorPage::setConnectionState);
    connect(_bleController, &BleController::dataReceived,
            _monitorPage, &MonitorPage::appendReceivedData);
    connect(_bleController, &BleController::dataSent,
            _monitorPage, &MonitorPage::appendSentData);
    connect(_bleController, &BleController::errorOccurred,
            _monitorPage, &MonitorPage::showError);
    connect(_bleController, &BleController::rawDataReceived,
            _rtcmPage, &RtcmPage::appendRawData);
    connect(_bleController, &BleController::connectionStateChanged,
            _rtcmPage, &RtcmPage::setConnectionState);

    // 传输方式切换时开关 BLE 持续扫描。
    connect(_monitorPage, &MonitorPage::transportChanged, this, [this](int transport) {
        _bleController->setAutoScan(transport == 1);
    });

    // 特征面板选择结果转发到 BLE 控制器，并同步最新特征列表。
    connect(_monitorPage, &MonitorPage::bleRxToggled,
            _bleController, &BleController::setRxEnabled);
    connect(_monitorPage, &MonitorPage::bleTxSelected,
            _bleController, &BleController::setTxCharacteristic);
    connect(_bleController, &BleController::gattUpdated,
            _monitorPage, &MonitorPage::updateBleCharacteristics);
#endif

    // 仅在串口监视与 RTCM3 解析页面显示串口配置工具栏。
    connect(this, &ElaWindow::navigationNodeClicked, this,
            [this](ElaNavigationType::NavigationNodeType, const QString& nodeKey) {
        _monitorPage->serialToolBar()->setVisible(nodeKey == _monitorPageKey || nodeKey == _rtcmPageKey);
    });
}
