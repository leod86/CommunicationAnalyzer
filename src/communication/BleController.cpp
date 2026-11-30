#include "communication/BleController.h"

namespace
{
// 连续数据流的最长聚合时间，保证界面周期性刷新。
constexpr int kMaximumFrameAccumulationMilliseconds = 500;
// 单个显示批次的最大缓存字节数，避免持续流耗尽内存。
constexpr qsizetype kMaximumFrameBytes = 64 * 1024;
// 扫描单次持续时间，单位毫秒。
constexpr int kScanTimeoutMilliseconds = 5000;
// 建立连接的最长等待时间，单位毫秒。
constexpr int kConnectTimeoutMilliseconds = 15000;
// 单次 BLE 写入的保守有效负载长度。
constexpr int kMinimumWriteChunkBytes = 20;
// ATT 协议为写入操作预留的三个字节开销。
constexpr int kAttHeaderBytes = 3;

// Nordic UART 服务及其收发特征。
const QBluetoothUuid kNordicUartServiceUuid(QUuid(QStringLiteral("6e400001-b5a3-f393-e0a9-e50e24dcca9e")));
const QBluetoothUuid kNordicUartRxUuid(QUuid(QStringLiteral("6e400003-b5a3-f393-e0a9-e50e24dcca9e")));
const QBluetoothUuid kNordicUartTxUuid(QUuid(QStringLiteral("6e400002-b5a3-f393-e0a9-e50e24dcca9e")));
// 常见 0xFFE0 透传服务及其单一收发特征。
const QBluetoothUuid kSerialServiceUuid(static_cast<quint16>(0xFFE0));
const QBluetoothUuid kSerialCharacteristicUuid(static_cast<quint16>(0xFFE1));
}

/*****************************************************
函数名称：BleController::BleController(QObject* parent)
入口参数：parent为父对象
出口参数：无
函数功能：初始化 BLE 控制器、连接超时计时器和断帧计时器
*****************************************************/
BleController::BleController(QObject* parent)
    : QObject(parent)
{
    _connectTimeoutTimer.setSingleShot(true);
    connect(&_connectTimeoutTimer, &QTimer::timeout, this, &BleController::handleConnectionTimeout);

    _frameTimer.setSingleShot(true);
    connect(&_frameTimer, &QTimer::timeout, this, &BleController::flushReceivedFrame);
}

/*****************************************************
函数名称：BleController::~BleController()
入口参数：无
出口参数：无
函数功能：释放控制器前停止扫描并断开连接
*****************************************************/
BleController::~BleController()
{
    if (_discoveryAgent)
    {
        _discoveryAgent->stop();
    }
    if (_controller)
    {
        // 先断开信号，避免析构过程中的回调访问已释放成员。
        disconnect(_controller, nullptr, this, nullptr);
        _controller->disconnectFromDevice();
    }
}

/*****************************************************
函数名称：void BleController::ensureDiscoveryAgent()
入口参数：无
出口参数：无
函数功能：首次扫描时创建扫描代理并连接全部扫描事件
*****************************************************/
void BleController::ensureDiscoveryAgent()
{
    if (_discoveryAgent)
    {
        return;
    }

    _discoveryAgent = new QBluetoothDeviceDiscoveryAgent(this);
    _discoveryAgent->setLowEnergyDiscoveryTimeout(kScanTimeoutMilliseconds);
    connect(_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &BleController::handleDeviceDiscovered);
    connect(_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceUpdated,
            this, &BleController::handleDeviceUpdated);
    connect(_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::finished,
            this, &BleController::handleScanFinished);
    connect(_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::canceled,
            this, &BleController::handleScanFinished);
    connect(_discoveryAgent, &QBluetoothDeviceDiscoveryAgent::errorOccurred,
            this, &BleController::handleScanError);
}

/*****************************************************
函数名称：QString BleController::deviceIdOf(const QBluetoothDeviceInfo& info) const
入口参数：info为扫描到的设备信息
出口参数：设备编号，无法获取时返回空字符串
函数功能：优先使用蓝牙地址，地址缺失时退回设备UUID
*****************************************************/
QString BleController::deviceIdOf(const QBluetoothDeviceInfo& info) const
{
    const QString address = info.address().toString();
    if (!address.isEmpty() && address != QStringLiteral("00:00:00:00:00:00"))
    {
        return address;
    }

    return info.deviceUuid().toString();
}

/*****************************************************
函数名称：QString BleController::deviceDescriptionOf(const QBluetoothDeviceInfo& info) const
入口参数：info为扫描到的设备信息
出口参数：设备显示描述
函数功能：组合设备名称与信号强度用于界面显示
*****************************************************/
QString BleController::deviceDescriptionOf(const QBluetoothDeviceInfo& info) const
{
    const QString name = info.name().trimmed();
    const QString displayName = name.isEmpty() ? QStringLiteral("未命名设备") : name;
    const int rssi = info.rssi();
    if (rssi == 0)
    {
        return displayName;
    }

    return QStringLiteral("%1 RSSI %2").arg(displayName).arg(rssi);
}

/*****************************************************
函数名称：void BleController::startScan()
入口参数：无
出口参数：无
函数功能：扫描低功耗蓝牙设备并增量发布设备列表
*****************************************************/
void BleController::startScan()
{
    if (_scanning)
    {
        return;
    }

    ensureDiscoveryAgent();

    _deviceIds.clear();
    _deviceDescriptions.clear();
    _cachedDevices.clear();
    _scanning = true;
    emit scanStateChanged(true);
    emit portsUpdated(_deviceIds, _deviceDescriptions);
    _discoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
}

/*****************************************************
函数名称：void BleController::handleDeviceDiscovered(const QBluetoothDeviceInfo& info)
入口参数：info为扫描到的设备信息
出口参数：无
函数功能：过滤非低功耗设备后加入设备列表
*****************************************************/
void BleController::handleDeviceDiscovered(const QBluetoothDeviceInfo& info)
{
    if (!info.coreConfigurations().testFlag(QBluetoothDeviceInfo::LowEnergyCoreConfiguration))
    {
        return;
    }

    addOrUpdateDevice(info);
}

/*****************************************************
函数名称：void BleController::handleDeviceUpdated(const QBluetoothDeviceInfo& info, QBluetoothDeviceInfo::Fields updatedFields)
入口参数：info为更新的设备信息，updatedFields为变化的字段
出口参数：无
函数功能：设备信息变化时刷新对应列表项
*****************************************************/
void BleController::handleDeviceUpdated(const QBluetoothDeviceInfo& info,
                                        QBluetoothDeviceInfo::Fields updatedFields)
{
    Q_UNUSED(updatedFields);
    if (!info.coreConfigurations().testFlag(QBluetoothDeviceInfo::LowEnergyCoreConfiguration))
    {
        return;
    }

    addOrUpdateDevice(info);
}

/*****************************************************
函数名称：void BleController::addOrUpdateDevice(const QBluetoothDeviceInfo& info)
入口参数：info为扫描到的设备信息
出口参数：无
函数功能：按设备编号去重后更新缓存并增量通知界面
*****************************************************/
void BleController::addOrUpdateDevice(const QBluetoothDeviceInfo& info)
{
    const QString id = deviceIdOf(info);
    if (id.isEmpty())
    {
        return;
    }

    _cachedDevices.insert(id, info);
    const QString description = deviceDescriptionOf(info);
    const int existingIndex = _deviceIds.indexOf(id);
    if (existingIndex >= 0)
    {
        if (existingIndex < _deviceDescriptions.size()
            && _deviceDescriptions.at(existingIndex) == description)
        {
            return;
        }
        _deviceDescriptions[existingIndex] = description;
    }
    else
    {
        _deviceIds.append(id);
        _deviceDescriptions.append(description);
    }

    emit portsUpdated(_deviceIds, _deviceDescriptions);
}

/*****************************************************
函数名称：void BleController::handleScanFinished()
入口参数：无
出口参数：无
函数功能：扫描结束后发布一次完整设备列表和扫描状态
*****************************************************/
void BleController::handleScanFinished()
{
    _scanning = false;
    emit scanStateChanged(false);
    emit portsUpdated(_deviceIds, _deviceDescriptions);
}

/*****************************************************
函数名称：QString BleController::scanErrorMessage(QBluetoothDeviceDiscoveryAgent::Error error) const
入口参数：error为扫描错误码
出口参数：中文错误提示
函数功能：把扫描错误码转换为可读的中文提示
*****************************************************/
QString BleController::scanErrorMessage(QBluetoothDeviceDiscoveryAgent::Error error) const
{
    switch (error)
    {
    case QBluetoothDeviceDiscoveryAgent::NoError:
        return QString();
    case QBluetoothDeviceDiscoveryAgent::PoweredOffError:
        return QStringLiteral("蓝牙已关闭，请开启蓝牙后重试");
    case QBluetoothDeviceDiscoveryAgent::InputOutputError:
        return QStringLiteral("蓝牙适配器不可用，请检查适配器状态");
    case QBluetoothDeviceDiscoveryAgent::InvalidBluetoothAdapterError:
        return QStringLiteral("未找到可用的蓝牙适配器");
    case QBluetoothDeviceDiscoveryAgent::UnsupportedDiscoveryMethod:
        return QStringLiteral("当前系统不支持低功耗蓝牙扫描");
    case QBluetoothDeviceDiscoveryAgent::UnknownError:
        break;
    default:
        break;
    }

    const QString detail = _discoveryAgent ? _discoveryAgent->errorString() : QString();
    return detail.isEmpty() ? QStringLiteral("BLE 扫描失败") : QStringLiteral("BLE 扫描失败：%1").arg(detail);
}

/*****************************************************
函数名称：void BleController::handleScanError(QBluetoothDeviceDiscoveryAgent::Error error)
入口参数：error为扫描错误码
出口参数：无
函数功能：结束扫描状态并发布中文错误提示
*****************************************************/
void BleController::handleScanError(QBluetoothDeviceDiscoveryAgent::Error error)
{
    if (error == QBluetoothDeviceDiscoveryAgent::NoError)
    {
        return;
    }

    _scanning = false;
    emit scanStateChanged(false);
    const QString message = scanErrorMessage(error);
    if (!message.isEmpty())
    {
        emit errorOccurred(message);
    }
}

/*****************************************************
函数名称：void BleController::openDevice(const QString& id)
入口参数：id为扫描列表中选中的设备编号
出口参数：无
函数功能：使用扫描缓存中的设备信息建立 BLE 连接
*****************************************************/
void BleController::openDevice(const QString& id)
{
    if (id.isEmpty())
    {
        emit errorOccurred(QStringLiteral("请选择有效 BLE 设备"));
        return;
    }

    if (_controller)
    {
        releaseConnection();
    }

    const auto cachedDevice = _cachedDevices.constFind(id);
    if (cachedDevice == _cachedDevices.constEnd())
    {
        emit errorOccurred(QStringLiteral("未找到 BLE 设备信息，请重新扫描"));
        return;
    }

    const QBluetoothDeviceInfo info = cachedDevice.value();
    const QString name = info.name().trimmed();
    _activeDeviceId = id;
    _activeDeviceName = name.isEmpty() ? QStringLiteral("未命名设备") : name;
    _discoveredServices.clear();
    _selectionStage = NordicStage;
    _genericServiceIndex = 0;

    _controller = QLowEnergyController::createCentral(info, this);
    if (_controller == nullptr)
    {
        emit errorOccurred(QStringLiteral("无法创建 BLE 连接"));
        _activeDeviceId.clear();
        _activeDeviceName.clear();
        return;
    }

    connect(_controller, &QLowEnergyController::connected,
            this, &BleController::handleControllerConnected);
    connect(_controller, &QLowEnergyController::disconnected,
            this, &BleController::handleControllerDisconnected);
    connect(_controller, &QLowEnergyController::errorOccurred,
            this, &BleController::handleControllerError);
    connect(_controller, &QLowEnergyController::serviceDiscovered,
            this, &BleController::handleServiceDiscovered);
    connect(_controller, &QLowEnergyController::discoveryFinished,
            this, &BleController::handleServiceDiscoveryFinished);

    _connectTimeoutTimer.start(kConnectTimeoutMilliseconds);
    _controller->connectToDevice();
}

/*****************************************************
函数名称：void BleController::handleControllerConnected()
入口参数：无
出口参数：无
函数功能：连接建立后开始枚举设备服务
*****************************************************/
void BleController::handleControllerConnected()
{
    if (_controller == nullptr)
    {
        return;
    }

    _discoveredServices.clear();
    _controller->discoverServices();
}

/*****************************************************
函数名称：void BleController::handleServiceDiscovered(const QBluetoothUuid& serviceUuid)
入口参数：serviceUuid为发现的服务UUID
出口参数：无
函数功能：记录连接过程中发现的服务
*****************************************************/
void BleController::handleServiceDiscovered(const QBluetoothUuid& serviceUuid)
{
    _discoveredServices.append(serviceUuid);
}

/*****************************************************
函数名称：void BleController::handleServiceDiscoveryFinished()
入口参数：无
出口参数：无
函数功能：服务枚举结束后按优先级选择可收发数据的服务
*****************************************************/
void BleController::handleServiceDiscoveryFinished()
{
    _selectionStage = NordicStage;
    _genericServiceIndex = 0;
    tryCurrentStage();
}

/*****************************************************
函数名称：void BleController::tryCurrentStage()
入口参数：无
出口参数：无
函数功能：按当前阶段创建服务对象，全部失败时报告未找到特征
*****************************************************/
void BleController::tryCurrentStage()
{
    // Nordic UART 服务优先，其次 0xFFE0 透传服务。
    if (_selectionStage == NordicStage)
    {
        if (_discoveredServices.contains(kNordicUartServiceUuid))
        {
            startServiceObject(kNordicUartServiceUuid);
            return;
        }
        _selectionStage = SerialStage;
    }

    if (_selectionStage == SerialStage)
    {
        if (_discoveredServices.contains(kSerialServiceUuid))
        {
            startServiceObject(kSerialServiceUuid);
            return;
        }
        _selectionStage = GenericStage;
        _genericServiceIndex = 0;
    }

    // 通用阶段逐个服务发现详情并查找可收发特征。
    if (_genericServiceIndex < _discoveredServices.size())
    {
        startServiceObject(_discoveredServices.at(_genericServiceIndex));
        return;
    }

    failServiceSelection();
}

/*****************************************************
函数名称：void BleController::advanceStage()
入口参数：无
出口参数：无
函数功能：当前服务不可用时进入下一个服务选择阶段
*****************************************************/
void BleController::advanceStage()
{
    releaseService();
    if (_selectionStage == NordicStage)
    {
        _selectionStage = SerialStage;
        _genericServiceIndex = 0;
    }
    else if (_selectionStage == SerialStage)
    {
        _selectionStage = GenericStage;
        _genericServiceIndex = 0;
    }
    else
    {
        ++_genericServiceIndex;
    }

    tryCurrentStage();
}

/*****************************************************
函数名称：void BleController::startServiceObject(const QBluetoothUuid& serviceUuid)
入口参数：serviceUuid为要发现详情的服务UUID
出口参数：无
函数功能：创建服务对象并开始发现特征与描述符
*****************************************************/
void BleController::startServiceObject(const QBluetoothUuid& serviceUuid)
{
    if (_controller == nullptr)
    {
        return;
    }

    releaseService();
    _service = _controller->createServiceObject(serviceUuid, this);
    if (_service == nullptr)
    {
        advanceStage();
        return;
    }

    connect(_service, &QLowEnergyService::stateChanged, this, &BleController::handleServiceStateChanged);
    connect(_service, &QLowEnergyService::errorOccurred, this, &BleController::handleServiceError);
    connect(_service, &QLowEnergyService::characteristicChanged,
            this, &BleController::handleCharacteristicChanged);
    _service->discoverDetails();
}

/*****************************************************
函数名称：void BleController::handleServiceStateChanged(QLowEnergyService::ServiceState state)
入口参数：state为服务状态
出口参数：无
函数功能：服务详情发现完成后选取收发特征
*****************************************************/
void BleController::handleServiceStateChanged(QLowEnergyService::ServiceState state)
{
    if (state != QLowEnergyService::RemoteServiceDiscovered || _service == nullptr)
    {
        return;
    }

    // 已知服务按固定特征UUID查找，通用服务按属性查找。
    const bool found = _selectionStage == GenericStage
        ? applyGenericCharacteristics()
        : applyKnownCharacteristics();
    if (!found)
    {
        advanceStage();
    }
}

/*****************************************************
函数名称：bool BleController::applyKnownCharacteristics()
入口参数：无
出口参数：是否找到可收发特征
函数功能：在 Nordic UART 或 0xFFE0 服务中查找收发特征
*****************************************************/
bool BleController::applyKnownCharacteristics()
{
    QBluetoothUuid notifyUuid = kNordicUartRxUuid;
    QBluetoothUuid writeUuid = kNordicUartTxUuid;
    if (_selectionStage == SerialStage)
    {
        notifyUuid = kSerialCharacteristicUuid;
        writeUuid = kSerialCharacteristicUuid;
    }

    QLowEnergyCharacteristic notifyCharacteristic;
    QLowEnergyCharacteristic writeCharacteristic;
    for (const QLowEnergyCharacteristic& characteristic : _service->characteristics())
    {
        const QBluetoothUuid uuid = characteristic.uuid();
        if (!notifyCharacteristic.isValid() && uuid == notifyUuid)
        {
            const QLowEnergyCharacteristic::PropertyTypes properties = characteristic.properties();
            if (properties.testFlag(QLowEnergyCharacteristic::Notify)
                || properties.testFlag(QLowEnergyCharacteristic::Indicate))
            {
                notifyCharacteristic = characteristic;
            }
        }
        if (!writeCharacteristic.isValid() && uuid == writeUuid)
        {
            const QLowEnergyCharacteristic::PropertyTypes properties = characteristic.properties();
            if (properties.testFlag(QLowEnergyCharacteristic::Write)
                || properties.testFlag(QLowEnergyCharacteristic::WriteNoResponse))
            {
                writeCharacteristic = characteristic;
            }
        }
    }

    if (!notifyCharacteristic.isValid() || !writeCharacteristic.isValid())
    {
        return false;
    }

    activateCharacteristics(notifyCharacteristic, writeCharacteristic);
    return true;
}

/*****************************************************
函数名称：bool BleController::applyGenericCharacteristics()
入口参数：无
出口参数：是否找到可收发特征
函数功能：取当前服务中第一个通知特征和第一个写入特征
*****************************************************/
bool BleController::applyGenericCharacteristics()
{
    QLowEnergyCharacteristic notifyCharacteristic;
    QLowEnergyCharacteristic writeCharacteristic;
    for (const QLowEnergyCharacteristic& characteristic : _service->characteristics())
    {
        const QLowEnergyCharacteristic::PropertyTypes properties = characteristic.properties();
        if (!notifyCharacteristic.isValid()
            && (properties.testFlag(QLowEnergyCharacteristic::Notify)
                || properties.testFlag(QLowEnergyCharacteristic::Indicate)))
        {
            notifyCharacteristic = characteristic;
        }
        if (!writeCharacteristic.isValid()
            && (properties.testFlag(QLowEnergyCharacteristic::Write)
                || properties.testFlag(QLowEnergyCharacteristic::WriteNoResponse)))
        {
            writeCharacteristic = characteristic;
        }
    }

    if (!notifyCharacteristic.isValid() || !writeCharacteristic.isValid())
    {
        return false;
    }

    activateCharacteristics(notifyCharacteristic, writeCharacteristic);
    return true;
}

/*****************************************************
函数名称：void BleController::activateCharacteristics(const QLowEnergyCharacteristic& notifyCharacteristic, const QLowEnergyCharacteristic& writeCharacteristic)
入口参数：notifyCharacteristic为通知特征，writeCharacteristic为写入特征
出口参数：无
函数功能：写入CCCD使能通知并发布连接成功状态
*****************************************************/
void BleController::activateCharacteristics(const QLowEnergyCharacteristic& notifyCharacteristic,
                                            const QLowEnergyCharacteristic& writeCharacteristic)
{
    _notifyCharacteristic = notifyCharacteristic;
    _writeCharacteristic = writeCharacteristic;

    const QLowEnergyDescriptor configurationDescriptor = notifyCharacteristic.descriptor(
        QBluetoothUuid(QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration));
    if (!configurationDescriptor.isValid())
    {
        emit errorOccurred(QStringLiteral("BLE 特征缺少通知配置描述符"));
        closeDevice();
        return;
    }

    // 特性支持Notify时使能通知，否则使能指示。
    const QByteArray configurationData =
        notifyCharacteristic.properties().testFlag(QLowEnergyCharacteristic::Notify)
        ? QLowEnergyCharacteristic::CCCDEnableNotification
        : QLowEnergyCharacteristic::CCCDEnableIndication;
    _service->writeDescriptor(configurationDescriptor, configurationData);

    _connectTimeoutTimer.stop();
    _connected = true;
    emit connectionStateChanged(true,
                                QStringLiteral("BLE %1 (%2)").arg(_activeDeviceName, _activeDeviceId));
}

/*****************************************************
函数名称：void BleController::failServiceSelection()
入口参数：无
出口参数：无
函数功能：报告未找到可收发特征并断开当前连接
*****************************************************/
void BleController::failServiceSelection()
{
    emit errorOccurred(QStringLiteral("未找到可收发数据的 BLE 特征"));
    closeDevice();
}

/*****************************************************
函数名称：void BleController::handleServiceError(QLowEnergyService::ServiceError error)
入口参数：error为服务错误码
出口参数：无
函数功能：发布服务操作错误，并在详情发现失败时继续尝试其他服务
*****************************************************/
void BleController::handleServiceError(QLowEnergyService::ServiceError error)
{
    if (error == QLowEnergyService::NoError)
    {
        return;
    }

    switch (error)
    {
    case QLowEnergyService::CharacteristicWriteError:
        emit errorOccurred(QStringLiteral("BLE 特征写入失败"));
        break;
    case QLowEnergyService::DescriptorWriteError:
        emit errorOccurred(QStringLiteral("BLE 通知配置写入失败"));
        break;
    case QLowEnergyService::CharacteristicReadError:
    case QLowEnergyService::DescriptorReadError:
        emit errorOccurred(QStringLiteral("BLE 特征读取失败"));
        break;
    default:
        emit errorOccurred(QStringLiteral("BLE 服务操作失败"));
        break;
    }

    // 详情尚未发现完成时说明该服务不可用，继续尝试下一个候选服务。
    if (_service != nullptr
        && _service->state() != QLowEnergyService::RemoteServiceDiscovered)
    {
        advanceStage();
    }
}

/*****************************************************
函数名称：void BleController::handleCharacteristicChanged(const QLowEnergyCharacteristic& characteristic, const QByteArray& value)
入口参数：characteristic为触发通知的特征，value为通知数据
出口参数：无
函数功能：按与串口一致的静默断帧规则聚合接收数据
*****************************************************/
void BleController::handleCharacteristicChanged(const QLowEnergyCharacteristic& characteristic,
                                                const QByteArray& value)
{
    if (!_connected || value.isEmpty())
    {
        return;
    }

    if (_notifyCharacteristic.isValid() && characteristic.uuid() != _notifyCharacteristic.uuid())
    {
        return;
    }

    if (_receiveBuffer.isEmpty())
    {
        _frameStartTimer.start();
    }
    _receiveBuffer.append(value);

    // 立即转发原始字节，供 RTCM3 等协议页面自行做流同步。
    emit rawDataReceived(value);

    if (_receiveBuffer.size() >= kMaximumFrameBytes
        || _frameStartTimer.elapsed() >= kMaximumFrameAccumulationMilliseconds)
    {
        flushReceivedFrame();
        return;
    }

    _frameTimer.start(_frameTimeoutMilliseconds);
}

/*****************************************************
函数名称：bool BleController::writeData(const QByteArray& data)
入口参数：data为待发送字节数据
出口参数：数据是否提交到 BLE 特征
函数功能：按当前 MTU 分包写入 BLE 写特征
*****************************************************/
bool BleController::writeData(const QByteArray& data)
{
    if (!_connected || _service == nullptr || !_writeCharacteristic.isValid())
    {
        emit errorOccurred(QStringLiteral("BLE 未连接"));
        return false;
    }

    if (data.isEmpty())
    {
        emit errorOccurred(QStringLiteral("发送数据不能为空"));
        return false;
    }

    const int mtu = _controller ? _controller->mtu() : 0;
    const int chunkBytes = qMax(kMinimumWriteChunkBytes, mtu - kAttHeaderBytes);
    const QLowEnergyService::WriteMode writeMode =
        _writeCharacteristic.properties().testFlag(QLowEnergyCharacteristic::WriteNoResponse)
        ? QLowEnergyService::WriteWithoutResponse
        : QLowEnergyService::WriteWithResponse;

    qsizetype offset = 0;
    while (offset < data.size())
    {
        const QByteArray chunk = data.mid(offset, chunkBytes);
        _service->writeCharacteristic(_writeCharacteristic, chunk, writeMode);
        offset += chunk.size();
    }

    emit dataSent(data);
    return true;
}

/*****************************************************
函数名称：void BleController::setFrameTimeout(int milliseconds)
入口参数：milliseconds为断帧等待时间，单位毫秒
出口参数：无
函数功能：更新 BLE 接收数据的静默断帧时间
*****************************************************/
void BleController::setFrameTimeout(int milliseconds)
{
    _frameTimeoutMilliseconds = qBound(1, milliseconds, 5000);
    if (_frameTimer.isActive())
    {
        _frameTimer.start(_frameTimeoutMilliseconds);
    }
}

/*****************************************************
函数名称：void BleController::flushReceivedFrame()
入口参数：无
出口参数：无
函数功能：静默时间到达后发布并清空当前完整接收帧
*****************************************************/
void BleController::flushReceivedFrame()
{
    _frameTimer.stop();
    if (_receiveBuffer.isEmpty())
    {
        _frameStartTimer.invalidate();
        return;
    }

    const QByteArray completeFrame = _receiveBuffer;
    _receiveBuffer.clear();
    _frameStartTimer.invalidate();
    emit dataReceived(completeFrame);
}

/*****************************************************
函数名称：void BleController::handleConnectionTimeout()
入口参数：无
出口参数：无
函数功能：连接超时后报告错误并断开
*****************************************************/
void BleController::handleConnectionTimeout()
{
    if (_connected)
    {
        return;
    }

    emit errorOccurred(QStringLiteral("BLE 连接超时，请重试"));
    closeDevice();
}

/*****************************************************
函数名称：QString BleController::controllerErrorMessage(QLowEnergyController::Error error) const
入口参数：error为控制器错误码
出口参数：中文错误提示
函数功能：把控制器错误码转换为可读的中文提示
*****************************************************/
QString BleController::controllerErrorMessage(QLowEnergyController::Error error) const
{
    switch (error)
    {
    case QLowEnergyController::NoError:
        return QString();
    case QLowEnergyController::ConnectionError:
        return QStringLiteral("BLE 连接失败");
    case QLowEnergyController::UnknownRemoteDeviceError:
        return QStringLiteral("未能找到 BLE 设备，请重新扫描");
    case QLowEnergyController::NetworkError:
        return QStringLiteral("BLE 连接异常断开");
    case QLowEnergyController::InvalidBluetoothAdapterError:
        return QStringLiteral("未找到可用的蓝牙适配器");
    case QLowEnergyController::AdvertisingError:
        return QStringLiteral("BLE 广播服务启动失败");
    case QLowEnergyController::RemoteHostClosedError:
        return QStringLiteral("BLE 设备已断开");
    default:
        break;
    }

    return QStringLiteral("BLE 连接失败");
}

/*****************************************************
函数名称：void BleController::handleControllerError(QLowEnergyController::Error error)
入口参数：error为控制器错误码
出口参数：无
函数功能：发布控制器错误并在不可恢复时断开连接
*****************************************************/
void BleController::handleControllerError(QLowEnergyController::Error error)
{
    if (error == QLowEnergyController::NoError)
    {
        return;
    }

    const QString message = controllerErrorMessage(error);
    if (!message.isEmpty())
    {
        emit errorOccurred(message);
    }

    releaseConnection();
}

/*****************************************************
函数名称：void BleController::handleControllerDisconnected()
入口参数：无
出口参数：无
函数功能：设备意外断开后清理连接并提示
*****************************************************/
void BleController::handleControllerDisconnected()
{
    const bool wasConnected = _connected;
    releaseConnection();
    if (wasConnected)
    {
        emit errorOccurred(QStringLiteral("BLE 设备已断开"));
    }
}

/*****************************************************
函数名称：void BleController::releaseService()
入口参数：无
出口参数：无
函数功能：断开信号并延迟释放当前服务对象
*****************************************************/
void BleController::releaseService()
{
    if (_service == nullptr)
    {
        return;
    }

    disconnect(_service, nullptr, this, nullptr);
    _service->deleteLater();
    _service = nullptr;
    _notifyCharacteristic = QLowEnergyCharacteristic();
    _writeCharacteristic = QLowEnergyCharacteristic();
}

/*****************************************************
函数名称：void BleController::releaseController()
入口参数：无
出口参数：无
函数功能：断开信号后断开并延迟释放当前控制器
*****************************************************/
void BleController::releaseController()
{
    if (_controller == nullptr)
    {
        return;
    }

    disconnect(_controller, nullptr, this, nullptr);
    _controller->disconnectFromDevice();
    _controller->deleteLater();
    _controller = nullptr;
}

/*****************************************************
函数名称：void BleController::releaseConnection()
入口参数：无
出口参数：无
函数功能：清空接收缓冲、释放服务与控制器并发布断开状态
*****************************************************/
void BleController::releaseConnection()
{
    _connectTimeoutTimer.stop();
    flushReceivedFrame();
    releaseService();
    releaseController();
    _connected = false;
    _discoveredServices.clear();
    _selectionStage = NordicStage;
    _genericServiceIndex = 0;
    _activeDeviceId.clear();
    _activeDeviceName.clear();
    emit connectionStateChanged(false, QStringLiteral("未连接"));
}

/*****************************************************
函数名称：void BleController::closeDevice()
入口参数：无
出口参数：无
函数功能：主动断开当前 BLE 连接
*****************************************************/
void BleController::closeDevice()
{
    releaseConnection();
}
