#include "viewmodels/ConnectionController.h"

#include "communication/SerialController.h"
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
#include "communication/BleController.h"
#endif

#include <QCoreApplication>
#include <QSerialPort>
#include <QSettings>

namespace
{
// 断帧等待时间范围，与旧界面输入框校验保持一致。
constexpr int kMinimumFrameTimeout = 1;
constexpr int kMaximumFrameTimeout = 5000;
// 单例实例，由 main 在创建 QML 引擎前构造。
ConnectionController* s_instance = nullptr;

/*****************************************************
函数名称：QVariantMap makeOption(const QString& text, int value)
入口参数：text为显示文字，value为枚举取值
出口参数：包含 text 与 value 的候选值项
函数功能：构造下拉选择使用的候选值项
*****************************************************/
QVariantMap makeOption(const QString& text, int value)
{
    QVariantMap option;
    option.insert(QStringLiteral("text"), text);
    option.insert(QStringLiteral("value"), value);
    return option;
}

/*****************************************************
函数名称：bool optionContains(const QVariantList& options, int value)
入口参数：options为候选值列表，value为待查找的取值
出口参数：候选值列表是否包含该取值
函数功能：校验设置中保存的枚举取值是否仍然合法
*****************************************************/
bool optionContains(const QVariantList& options, int value)
{
    for (const QVariant& option : options)
    {
        if (option.toMap().value(QStringLiteral("value")).toInt() == value)
        {
            return true;
        }
    }

    return false;
}
}

/*****************************************************
函数名称：ConnectionController* ConnectionController::create(QQmlEngine*, QJSEngine*)
入口参数：engine为所属 QML 引擎，scriptEngine为脚本引擎
出口参数：QML 单例使用的唯一实例
函数功能：把 main 中提前创建的实例返回给 QML，并声明由 C++ 持有
*****************************************************/
ConnectionController* ConnectionController::create(QQmlEngine* engine, QJSEngine* scriptEngine)
{
    Q_UNUSED(engine);
    Q_UNUSED(scriptEngine);

    if (s_instance == nullptr)
    {
        // 兜底：main 未提前创建时构造一个随应用生命周期存活的实例。
        s_instance = new ConnectionController(QCoreApplication::instance());
    }

    // 实例由 C++ 持有，QML 引擎销毁时不得删除。
    QQmlEngine::setObjectOwnership(s_instance, QQmlEngine::CppOwnership);
    return s_instance;
}

/*****************************************************
函数名称：ConnectionController::ConnectionController(QObject* parent)
入口参数：parent为父对象
出口参数：无
函数功能：读取硬件参数、创建串口与 BLE 通道并完成信号连接与首次刷新
*****************************************************/
ConnectionController::ConnectionController(QObject* parent)
    : QObject(parent)
{
    s_instance = this;

    // 候选值文字与取值同旧工具栏一致。
    _dataBitsOptions = {makeOption(QStringLiteral("5"), static_cast<int>(QSerialPort::Data5)),
                        makeOption(QStringLiteral("6"), static_cast<int>(QSerialPort::Data6)),
                        makeOption(QStringLiteral("7"), static_cast<int>(QSerialPort::Data7)),
                        makeOption(QStringLiteral("8"), static_cast<int>(QSerialPort::Data8))};
    _parityOptions = {makeOption(QStringLiteral("无校验"), static_cast<int>(QSerialPort::NoParity)),
                      makeOption(QStringLiteral("奇校验"), static_cast<int>(QSerialPort::OddParity)),
                      makeOption(QStringLiteral("偶校验"), static_cast<int>(QSerialPort::EvenParity)),
                      makeOption(QStringLiteral("标记校验"), static_cast<int>(QSerialPort::MarkParity)),
                      makeOption(QStringLiteral("空格校验"), static_cast<int>(QSerialPort::SpaceParity))};
    _stopBitsOptions = {makeOption(QStringLiteral("1"), static_cast<int>(QSerialPort::OneStop)),
                        makeOption(QStringLiteral("1.5"), static_cast<int>(QSerialPort::OneAndHalfStop)),
                        makeOption(QStringLiteral("2"), static_cast<int>(QSerialPort::TwoStop))};

    loadSettings();

    _serialController = new SerialController(this);
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    _bleController = new BleController(this);
#endif
    initializeConnections();

    // 同步已保存的断帧时间，首次启动刷新端口列表，BLE 通道按传输方式自动扫描。
    _serialController->setFrameTimeout(_frameTimeout);
    _serialController->refreshPorts();
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    _bleController->setFrameTimeout(_frameTimeout);
    _bleController->setAutoScan(_transport == 1);
#endif
}

/*****************************************************
函数名称：ConnectionController::~ConnectionController()
入口参数：无
出口参数：无
函数功能：释放连接控制器，内部通道随父对象析构
*****************************************************/
ConnectionController::~ConnectionController()
{
    if (s_instance == this)
    {
        s_instance = nullptr;
    }
}

/*****************************************************
函数名称：void ConnectionController::loadSettings()
入口参数：无
出口参数：无
函数功能：读取传输方式、首选端口、串口参数与断帧时间
*****************************************************/
void ConnectionController::loadSettings()
{
    QSettings settings;
    _preferredPortName = settings.value(QStringLiteral("hardware/port")).toString();
    _preferredBleDeviceId = settings.value(QStringLiteral("hardware/bleDevice")).toString();

    // 未编译 BLE 支持时回落到串口。
    const int storedTransport = settings.value(QStringLiteral("hardware/transport"), 0).toInt();
    _transport = (bleAvailable() && storedTransport == 1) ? 1 : 0;

    const QString storedBaudRate =
        settings.value(QStringLiteral("hardware/baudRate"), QStringLiteral("115200")).toString();
    _baudRate = baudRates().contains(storedBaudRate) ? storedBaudRate : QStringLiteral("115200");

    const int storedDataBits =
        settings.value(QStringLiteral("hardware/dataBits"), static_cast<int>(QSerialPort::Data8)).toInt();
    _dataBits = optionContains(_dataBitsOptions, storedDataBits) ? storedDataBits
                                                                : static_cast<int>(QSerialPort::Data8);

    const int storedParity =
        settings.value(QStringLiteral("hardware/parity"), static_cast<int>(QSerialPort::NoParity)).toInt();
    _parity = optionContains(_parityOptions, storedParity) ? storedParity
                                                          : static_cast<int>(QSerialPort::NoParity);

    const int storedStopBits =
        settings.value(QStringLiteral("hardware/stopBits"), static_cast<int>(QSerialPort::OneStop)).toInt();
    _stopBits = optionContains(_stopBitsOptions, storedStopBits) ? storedStopBits
                                                                : static_cast<int>(QSerialPort::OneStop);

    _frameTimeout = qBound(kMinimumFrameTimeout,
                           settings.value(QStringLiteral("hardware/frameTimeout"), 20).toInt(),
                           kMaximumFrameTimeout);
}

/*****************************************************
函数名称：void ConnectionController::saveSettings()
入口参数：无
出口参数：无
函数功能：保存传输方式、首选端口、串口参数与断帧时间
*****************************************************/
void ConnectionController::saveSettings()
{
    QSettings settings;
    settings.setValue(QStringLiteral("hardware/transport"), _transport);
    settings.setValue(QStringLiteral("hardware/bleDevice"), _preferredBleDeviceId);
    settings.setValue(QStringLiteral("hardware/port"), _preferredPortName);
    settings.setValue(QStringLiteral("hardware/baudRate"), _baudRate);
    settings.setValue(QStringLiteral("hardware/dataBits"), _dataBits);
    settings.setValue(QStringLiteral("hardware/parity"), _parity);
    settings.setValue(QStringLiteral("hardware/stopBits"), _stopBits);
    settings.setValue(QStringLiteral("hardware/frameTimeout"), _frameTimeout);
}

/*****************************************************
函数名称：void ConnectionController::initializeConnections()
入口参数：无
出口参数：无
函数功能：把串口与 BLE 通道的状态、数据和错误事件转发为本模块属性与信号
*****************************************************/
void ConnectionController::initializeConnections()
{
    // 串口通道事件。
    connect(_serialController, &SerialController::portsUpdated,
            this, &ConnectionController::handleSerialPortsUpdated);
    connect(_serialController, &SerialController::connectionStateChanged,
            this, &ConnectionController::handleConnectionStateChanged);
    connect(_serialController, &SerialController::dataReceived,
            this, &ConnectionController::dataReceived);
    connect(_serialController, &SerialController::dataSent,
            this, &ConnectionController::dataSent);
    connect(_serialController, &SerialController::rawDataReceived,
            this, &ConnectionController::rawDataReceived);
    connect(_serialController, &SerialController::errorOccurred,
            this, &ConnectionController::handleError);

#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    // BLE 通道事件。
    connect(_bleController, &BleController::portsUpdated,
            this, &ConnectionController::handleBlePortsUpdated);
    connect(_bleController, &BleController::scanStateChanged,
            this, &ConnectionController::handleBleScanningChanged);
    connect(_bleController, &BleController::connectionStateChanged,
            this, &ConnectionController::handleConnectionStateChanged);
    connect(_bleController, &BleController::gattUpdated,
            this, &ConnectionController::handleBleGattUpdated);
    connect(_bleController, &BleController::dataReceived,
            this, &ConnectionController::dataReceived);
    connect(_bleController, &BleController::dataSent,
            this, &ConnectionController::dataSent);
    connect(_bleController, &BleController::rawDataReceived,
            this, &ConnectionController::rawDataReceived);
    connect(_bleController, &BleController::errorOccurred,
            this, &ConnectionController::handleError);
#endif
}

/*****************************************************
函数名称：int ConnectionController::transport() const
入口参数：无
出口参数：当前传输方式，0为串口，1为BLE
函数功能：返回当前传输方式
*****************************************************/
int ConnectionController::transport() const
{
    return _transport;
}

/*****************************************************
函数名称：void ConnectionController::setTransport(int transport)
入口参数：transport为传输方式，0为串口，1为BLE
出口参数：无
函数功能：切换传输方式，重填端口列表并按新通道恢复状态文字
*****************************************************/
void ConnectionController::setTransport(int transport)
{
    const int normalized = (bleAvailable() && transport == 1) ? 1 : 0;
    if (_transport == normalized)
    {
        return;
    }

    _transport = normalized;

    // 切换通道时清空当前选择，按目标通道的首选项重填端口列表。
    _currentPortId.clear();
    rebuildPorts(true);

#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    // 传输方式切换时开关 BLE 持续扫描。
    _bleController->setAutoScan(_transport == 1);
#endif

    updateIdleStatus();
    emit transportChanged();
    saveSettings();
}

/*****************************************************
函数名称：bool ConnectionController::bleAvailable() const
入口参数：无
出口参数：是否编译了 BLE 通道
函数功能：向界面说明 BLE 传输方式是否可选
*****************************************************/
bool ConnectionController::bleAvailable() const
{
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    return true;
#else
    return false;
#endif
}

/*****************************************************
函数名称：QVariantList ConnectionController::ports() const
入口参数：无
出口参数：当前传输方式的端口列表
函数功能：返回端口下拉使用的列表项
*****************************************************/
QVariantList ConnectionController::ports() const
{
    return _ports;
}

/*****************************************************
函数名称：QString ConnectionController::currentPortId() const
入口参数：无
出口参数：当前端口编号
函数功能：返回当前选择的端口编号
*****************************************************/
QString ConnectionController::currentPortId() const
{
    return _currentPortId;
}

/*****************************************************
函数名称：void ConnectionController::setCurrentPortId(const QString& portId)
入口参数：portId为选择的端口编号
出口参数：无
函数功能：记录当前端口选择并按传输方式保存首选设备
*****************************************************/
void ConnectionController::setCurrentPortId(const QString& portId)
{
    if (_currentPortId == portId)
    {
        return;
    }

    _currentPortId = portId;
    storePreferredPort();
    emit currentPortIdChanged();
}

/*****************************************************
函数名称：QStringList ConnectionController::baudRates() const
入口参数：无
出口参数：波特率候选值列表
函数功能：返回工具栏波特率下拉使用的固定候选值
*****************************************************/
QStringList ConnectionController::baudRates() const
{
    return {QStringLiteral("1200"), QStringLiteral("2400"), QStringLiteral("4800"),
            QStringLiteral("9600"), QStringLiteral("19200"), QStringLiteral("38400"),
            QStringLiteral("57600"), QStringLiteral("115200"), QStringLiteral("230400"),
            QStringLiteral("460800"), QStringLiteral("921600")};
}

/*****************************************************
函数名称：QString ConnectionController::baudRate() const
入口参数：无
出口参数：当前波特率文本
函数功能：返回当前波特率
*****************************************************/
QString ConnectionController::baudRate() const
{
    return _baudRate;
}

/*****************************************************
函数名称：void ConnectionController::setBaudRate(const QString& baudRate)
入口参数：baudRate为波特率文本
出口参数：无
函数功能：校验并保存波特率
*****************************************************/
void ConnectionController::setBaudRate(const QString& baudRate)
{
    if (_baudRate == baudRate || !baudRates().contains(baudRate))
    {
        return;
    }

    _baudRate = baudRate;
    emit baudRateChanged();
    saveSettings();
}

/*****************************************************
函数名称：int ConnectionController::dataBits() const
入口参数：无
出口参数：数据位枚举值
函数功能：返回当前数据位
*****************************************************/
int ConnectionController::dataBits() const
{
    return _dataBits;
}

/*****************************************************
函数名称：void ConnectionController::setDataBits(int dataBits)
入口参数：dataBits为 QSerialPort::DataBits 枚举值
出口参数：无
函数功能：校验并保存数据位
*****************************************************/
void ConnectionController::setDataBits(int dataBits)
{
    if (_dataBits == dataBits || !optionContains(_dataBitsOptions, dataBits))
    {
        return;
    }

    _dataBits = dataBits;
    emit dataBitsChanged();
    saveSettings();
}

/*****************************************************
函数名称：int ConnectionController::parity() const
入口参数：无
出口参数：校验位枚举值
函数功能：返回当前校验位
*****************************************************/
int ConnectionController::parity() const
{
    return _parity;
}

/*****************************************************
函数名称：void ConnectionController::setParity(int parity)
入口参数：parity为 QSerialPort::Parity 枚举值
出口参数：无
函数功能：校验并保存校验位
*****************************************************/
void ConnectionController::setParity(int parity)
{
    if (_parity == parity || !optionContains(_parityOptions, parity))
    {
        return;
    }

    _parity = parity;
    emit parityChanged();
    saveSettings();
}

/*****************************************************
函数名称：int ConnectionController::stopBits() const
入口参数：无
出口参数：停止位枚举值
函数功能：返回当前停止位
*****************************************************/
int ConnectionController::stopBits() const
{
    return _stopBits;
}

/*****************************************************
函数名称：void ConnectionController::setStopBits(int stopBits)
入口参数：stopBits为 QSerialPort::StopBits 枚举值
出口参数：无
函数功能：校验并保存停止位
*****************************************************/
void ConnectionController::setStopBits(int stopBits)
{
    if (_stopBits == stopBits || !optionContains(_stopBitsOptions, stopBits))
    {
        return;
    }

    _stopBits = stopBits;
    emit stopBitsChanged();
    saveSettings();
}

/*****************************************************
函数名称：QVariantList ConnectionController::dataBitsOptions() const
入口参数：无
出口参数：数据位候选值
函数功能：返回数据位下拉使用的候选值
*****************************************************/
QVariantList ConnectionController::dataBitsOptions() const
{
    return _dataBitsOptions;
}

/*****************************************************
函数名称：QVariantList ConnectionController::parityOptions() const
入口参数：无
出口参数：校验位候选值
函数功能：返回校验位下拉使用的候选值
*****************************************************/
QVariantList ConnectionController::parityOptions() const
{
    return _parityOptions;
}

/*****************************************************
函数名称：QVariantList ConnectionController::stopBitsOptions() const
入口参数：无
出口参数：停止位候选值
函数功能：返回停止位下拉使用的候选值
*****************************************************/
QVariantList ConnectionController::stopBitsOptions() const
{
    return _stopBitsOptions;
}

/*****************************************************
函数名称：int ConnectionController::frameTimeout() const
入口参数：无
出口参数：断帧等待时间，单位毫秒
函数功能：返回当前断帧等待时间
*****************************************************/
int ConnectionController::frameTimeout() const
{
    return _frameTimeout;
}

/*****************************************************
函数名称：void ConnectionController::setFrameTimeout(int frameTimeout)
入口参数：frameTimeout为断帧等待时间，单位毫秒
出口参数：无
函数功能：规范断帧时间并同步到两个通道，同时保存配置
*****************************************************/
void ConnectionController::setFrameTimeout(int frameTimeout)
{
    const int normalized = qBound(kMinimumFrameTimeout, frameTimeout, kMaximumFrameTimeout);
    if (_frameTimeout == normalized)
    {
        return;
    }

    _frameTimeout = normalized;
    _serialController->setFrameTimeout(normalized);
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    _bleController->setFrameTimeout(normalized);
#endif
    emit frameTimeoutChanged();
    saveSettings();
}

/*****************************************************
函数名称：bool ConnectionController::connected() const
入口参数：无
出口参数：当前通道是否已连接
函数功能：返回连接状态
*****************************************************/
bool ConnectionController::connected() const
{
    return _connected;
}

/*****************************************************
函数名称：bool ConnectionController::bleScanning() const
入口参数：无
出口参数：BLE 是否正在扫描
函数功能：返回 BLE 扫描状态
*****************************************************/
bool ConnectionController::bleScanning() const
{
    return _bleScanning;
}

/*****************************************************
函数名称：QString ConnectionController::statusText() const
入口参数：无
出口参数：状态栏文字
函数功能：返回当前状态栏文字
*****************************************************/
QString ConnectionController::statusText() const
{
    return _statusText;
}

/*****************************************************
函数名称：bool ConnectionController::holdPortList() const
入口参数：无
出口参数：端口下拉是否展开
函数功能：返回端口列表刷新是否被挂起
*****************************************************/
bool ConnectionController::holdPortList() const
{
    return _holdPortList;
}

/*****************************************************
函数名称：void ConnectionController::setHoldPortList(bool hold)
入口参数：hold为端口下拉是否展开
出口参数：无
函数功能：下拉展开期间挂起 BLE 列表刷新，关闭后应用挂起的列表
*****************************************************/
void ConnectionController::setHoldPortList(bool hold)
{
    if (_holdPortList == hold)
    {
        return;
    }

    _holdPortList = hold;
    emit holdPortListChanged();

    if (hold || !_bleRefreshPending)
    {
        return;
    }

    // 下拉关闭后应用挂起的 BLE 列表，避免列表跳动。
    _bleRefreshPending = false;
    if (_transport == 1)
    {
        rebuildPorts(false);
    }
}

/*****************************************************
函数名称：QVariantList ConnectionController::bleCharacteristics() const
入口参数：无
出口参数：BLE 特征列表
函数功能：返回特征选择面板使用的列表
*****************************************************/
QVariantList ConnectionController::bleCharacteristics() const
{
    return _bleCharacteristics;
}

/*****************************************************
函数名称：void ConnectionController::refresh()
入口参数：无
出口参数：无
函数功能：BLE 模式下重新扫描设备，串口模式下刷新端口列表
*****************************************************/
void ConnectionController::refresh()
{
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    if (_transport == 1)
    {
        _bleController->startScan();
        return;
    }
#endif

    _serialController->refreshPorts();
}

/*****************************************************
函数名称：void ConnectionController::toggleConnection()
入口参数：无
出口参数：无
函数功能：按当前状态请求关闭通道或打开当前选择的端口
*****************************************************/
void ConnectionController::toggleConnection()
{
    if (_connected)
    {
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
        if (_transport == 1)
        {
            _bleController->closeDevice();
            return;
        }
#endif
        _serialController->closePort();
        return;
    }

    if (_ports.isEmpty())
    {
        emit notify(QStringLiteral("error"), QStringLiteral("操作失败"),
                    _transport == 1 ? QStringLiteral("没有可用 BLE 设备") : QStringLiteral("没有可用串口"));
        return;
    }

#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    // BLE 模式按设备编号请求连接。
    if (_transport == 1)
    {
        emit notify(QStringLiteral("info"), QStringLiteral("BLE 连接"),
                    QStringLiteral("正在连接 %1").arg(_currentPortId));
        _bleController->openDevice(_currentPortId);
        return;
    }
#endif

    emit notify(QStringLiteral("info"), QStringLiteral("串口连接"),
                QStringLiteral("正在连接 %1").arg(_currentPortId));
    _serialController->openPort(_currentPortId, _baudRate.toInt(), _dataBits, _parity, _stopBits);
}

/*****************************************************
函数名称：void ConnectionController::send(const QByteArray& data)
入口参数：data为待发送字节
出口参数：无
函数功能：按当前传输方式把数据写入对应通道
*****************************************************/
void ConnectionController::send(const QByteArray& data)
{
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    if (_transport == 1)
    {
        _bleController->writeData(data);
        return;
    }
#endif

    _serialController->writeData(data);
}

/*****************************************************
函数名称：void ConnectionController::setBleRx(const QString& serviceUuid, const QString& uuid, bool enabled)
入口参数：serviceUuid为服务UUID，uuid为特征UUID，enabled为是否使能接收
出口参数：无
函数功能：把特征接收选择转发给 BLE 通道
*****************************************************/
void ConnectionController::setBleRx(const QString& serviceUuid, const QString& uuid, bool enabled)
{
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    _bleController->setRxEnabled(serviceUuid, uuid, enabled);
#else
    Q_UNUSED(serviceUuid);
    Q_UNUSED(uuid);
    Q_UNUSED(enabled);
#endif
}

/*****************************************************
函数名称：void ConnectionController::setBleTx(const QString& serviceUuid, const QString& uuid)
入口参数：serviceUuid为服务UUID，uuid为特征UUID，传空表示不发送
出口参数：无
函数功能：把发送特征选择转发给 BLE 通道
*****************************************************/
void ConnectionController::setBleTx(const QString& serviceUuid, const QString& uuid)
{
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    _bleController->setTxCharacteristic(serviceUuid, uuid);
#else
    Q_UNUSED(serviceUuid);
    Q_UNUSED(uuid);
#endif
}

/*****************************************************
函数名称：void ConnectionController::rebuildPorts(bool resetCurrent)
入口参数：resetCurrent为是否放弃当前选择重新取首选项
出口参数：无
函数功能：按当前通道缓存重建端口列表，保留当前选择或回落到首选项
*****************************************************/
void ConnectionController::rebuildPorts(bool resetCurrent)
{
    const bool bleMode = (_transport == 1);
    const QStringList& ids = bleMode ? _bleIds : _portIds;
    const QStringList& descriptions = bleMode ? _bleDescriptions : _portDescriptions;
    const QString preferredId = bleMode ? _preferredBleDeviceId : _preferredPortName;
    const QString targetId = (resetCurrent || _currentPortId.isEmpty()) ? preferredId : _currentPortId;

    QVariantList items;
    for (int index = 0; index < ids.size(); ++index)
    {
        const QString description =
            index < descriptions.size() ? descriptions.at(index).trimmed() : QString();
        // BLE 描述已包含名称与信号强度，不再拼接设备编号。
        QString displayText = ids.at(index);
        if (!description.isEmpty())
        {
            displayText = bleMode ? description
                                  : QStringLiteral("%1 - %2").arg(ids.at(index), description);
        }

        QVariantMap item;
        item.insert(QStringLiteral("id"), ids.at(index));
        item.insert(QStringLiteral("text"), displayText);
        item.insert(QStringLiteral("tip"), bleMode ? ids.at(index) : displayText);
        items.append(item);
    }

    _ports = items;
    emit portsChanged();

    // 保留当前选择，找不到时回落到首选项，再回落到列表首项。
    QString selected = targetId;
    if (!ids.contains(selected))
    {
        selected = ids.isEmpty() ? QString() : ids.first();
    }
    if (_currentPortId != selected)
    {
        _currentPortId = selected;
        emit currentPortIdChanged();
    }

    // 首次运行没有首选项时记录当前选择。
    if (preferredId.isEmpty() && !ids.isEmpty())
    {
        storePreferredPort();
    }
}

/*****************************************************
函数名称：void ConnectionController::updateIdleStatus()
入口参数：无
出口参数：无
函数功能：未连接时按当前通道与端口列表刷新状态文字
*****************************************************/
void ConnectionController::updateIdleStatus()
{
    if (_connected)
    {
        return;
    }

    if (_ports.isEmpty())
    {
        setStatusText(_transport == 1 ? QStringLiteral("未发现 BLE 设备")
                                      : QStringLiteral("未发现可用串口"));
        return;
    }

    setStatusText(QStringLiteral("未连接"));
}

/*****************************************************
函数名称：void ConnectionController::setStatusText(const QString& text)
入口参数：text为新的状态栏文字
出口参数：无
函数功能：更新状态栏文字并通知界面
*****************************************************/
void ConnectionController::setStatusText(const QString& text)
{
    if (_statusText == text)
    {
        return;
    }

    _statusText = text;
    emit statusTextChanged();
}

/*****************************************************
函数名称：void ConnectionController::updateBleCharacteristics(const QVariantList& characteristics)
入口参数：characteristics为最新的特征列表
出口参数：无
函数功能：更新特征列表并通知界面
*****************************************************/
void ConnectionController::updateBleCharacteristics(const QVariantList& characteristics)
{
    _bleCharacteristics = characteristics;
    emit bleCharacteristicsChanged();
}

/*****************************************************
函数名称：void ConnectionController::storePreferredPort()
入口参数：无
出口参数：无
函数功能：按当前传输方式记录首选设备并保存配置
*****************************************************/
void ConnectionController::storePreferredPort()
{
    if (_transport == 1)
    {
        _preferredBleDeviceId = _currentPortId;
    }
    else
    {
        _preferredPortName = _currentPortId;
    }

    saveSettings();
}

/*****************************************************
函数名称：void ConnectionController::handleSerialPortsUpdated(const QStringList&, const QStringList&)
入口参数：portNames为串口名列表，descriptions为设备描述列表
出口参数：无
函数功能：缓存串口列表，串口模式刷新端口列表并给出拔出提示
*****************************************************/
void ConnectionController::handleSerialPortsUpdated(const QStringList& portNames,
                                                   const QStringList& descriptions)
{
    // 串口列表与 BLE 列表分别缓存，仅在串口模式下重填端口列表。
    const bool previouslyHadPorts = !_portIds.isEmpty();
    _portIds = portNames;
    _portDescriptions = descriptions;
    if (_transport != 0)
    {
        return;
    }

    rebuildPorts(false);
    updateIdleStatus();
    if (previouslyHadPorts && _portIds.isEmpty())
    {
        emit notify(QStringLiteral("warning"), QStringLiteral("串口设备"),
                    QStringLiteral("未检测到可用串口，设备可能已拔出"));
    }
}

/*****************************************************
函数名称：void ConnectionController::handleBlePortsUpdated(const QStringList&, const QStringList&)
入口参数：ids为BLE设备编号列表，descriptions为设备描述列表
出口参数：无
函数功能：缓存 BLE 设备列表，BLE 模式且下拉未展开时刷新端口列表
*****************************************************/
void ConnectionController::handleBlePortsUpdated(const QStringList& ids,
                                                 const QStringList& descriptions)
{
    _bleIds = ids;
    _bleDescriptions = descriptions;

    // 端口下拉展开期间挂起刷新，关闭后由 setHoldPortList 应用。
    if (_holdPortList)
    {
        _bleRefreshPending = true;
        return;
    }

    if (_transport != 1)
    {
        return;
    }

    rebuildPorts(false);
    updateIdleStatus();
}

/*****************************************************
函数名称：void ConnectionController::handleBleScanningChanged(bool)
入口参数：scanning为BLE是否正在扫描
出口参数：无
函数功能：记录扫描状态，扫描中且无设备时更新状态文字
*****************************************************/
void ConnectionController::handleBleScanningChanged(bool scanning)
{
    if (_bleScanning != scanning)
    {
        _bleScanning = scanning;
        emit bleScanningChanged();
    }

    if (_transport != 1 || _connected)
    {
        return;
    }

    // 扫描中且无设备时给出提示，刷新按钮不禁用。
    if (scanning && _bleIds.isEmpty())
    {
        setStatusText(QStringLiteral("正在扫描 BLE 设备"));
    }
}

/*****************************************************
函数名称：void ConnectionController::handleConnectionStateChanged(bool, const QString&)
入口参数：connected为连接状态，description为状态描述
出口参数：无
函数功能：同步连接状态、状态文字、特征面板与提示条
*****************************************************/
void ConnectionController::handleConnectionStateChanged(bool connected, const QString& description)
{
    const bool wasConnected = _connected;
    _connected = connected;

    if (!connected)
    {
        // 断开后清空特征列表与待弹出标记。
        _blePanelAutoShowPending = false;
        updateBleCharacteristics(QVariantList());
    }
    else if (_blePanelAutoShowPending && _transport == 1)
    {
        // 未自动识别收发特征时连接成功后自动弹出面板。
        _blePanelAutoShowPending = false;
        emit bleCharacteristicPanelRequested();
    }

    setStatusText(connected ? QStringLiteral("已连接：%1").arg(description) : description);
    if (wasConnected != connected)
    {
        emit connectedChanged();
    }

    if (connected && !wasConnected)
    {
        emit notify(QStringLiteral("success"), QStringLiteral("连接成功"), description);
    }
    else if (!connected && wasConnected)
    {
        emit notify(QStringLiteral("info"), QStringLiteral("连接已断开"), description);
    }
}

/*****************************************************
函数名称：void ConnectionController::handleError(const QString&)
入口参数：message为错误描述
出口参数：无
函数功能：把通道错误提示到界面
*****************************************************/
void ConnectionController::handleError(const QString& message)
{
    emit notify(QStringLiteral("error"), QStringLiteral("操作失败"), message);
}

#ifdef COMMUNICATION_ANALYZER_HAS_BLE
/*****************************************************
函数名称：void ConnectionController::handleBleGattUpdated(const QList<BleCharacteristicInfo>&)
入口参数：characteristics为当前可用特征列表
出口参数：无
函数功能：把特征列表转换为界面数据，并准备收发特征未识别时的自动弹出
*****************************************************/
void ConnectionController::handleBleGattUpdated(const QList<BleCharacteristicInfo>& characteristics)
{
    QVariantList items;
    for (const BleCharacteristicInfo& info : characteristics)
    {
        QVariantMap item;
        item.insert(QStringLiteral("serviceUuid"), info.serviceUuid);
        item.insert(QStringLiteral("serviceName"), info.serviceName);
        item.insert(QStringLiteral("uuid"), info.uuid);
        item.insert(QStringLiteral("name"), info.name);
        item.insert(QStringLiteral("canNotify"), info.canNotify);
        item.insert(QStringLiteral("canWrite"), info.canWrite);
        item.insert(QStringLiteral("rxEnabled"), info.rxEnabled);
        item.insert(QStringLiteral("txSelected"), info.txSelected);
        items.append(item);
    }
    updateBleCharacteristics(items);

    if (characteristics.isEmpty())
    {
        _blePanelAutoShowPending = false;
        return;
    }

    // 没有任何特征处于收发状态时，连接成功后自动弹出面板。
    bool hasRx = false;
    bool hasTx = false;
    for (const BleCharacteristicInfo& info : characteristics)
    {
        hasRx = hasRx || info.rxEnabled;
        hasTx = hasTx || info.txSelected;
    }
    _blePanelAutoShowPending = !hasRx && !hasTx;
    if (_blePanelAutoShowPending && _connected && _transport == 1)
    {
        _blePanelAutoShowPending = false;
        emit bleCharacteristicPanelRequested();
    }
}
#endif
