#include "communication/BleController.h"

#include <QDateTime>

#include <algorithm>

namespace
{
// 连续数据流的最长聚合时间，保证界面周期性刷新。
constexpr int kMaximumFrameAccumulationMilliseconds = 500;
// 单个显示批次的最大缓存字节数，避免持续流耗尽内存。
constexpr qsizetype kMaximumFrameBytes = 64 * 1024;
// 手动扫描单次持续时间，单位毫秒。
constexpr int kScanTimeoutMilliseconds = 5000;
// 建立连接的最长等待时间，单位毫秒。
constexpr int kConnectTimeoutMilliseconds = 15000;
// 设备列表更新的最小间隔，单位毫秒。
constexpr int kPortsEmitIntervalMilliseconds = 1000;
// 过期设备清理周期，单位毫秒。
constexpr int kPruneIntervalMilliseconds = 2000;
// 设备未再被扫描到的保留时间，单位毫秒。
constexpr int kDeviceExpireMilliseconds = 15000;
// 单次 BLE 写入的保守有效负载长度。
constexpr int kMinimumWriteChunkBytes = 20;
// ATT 协议为写入操作预留的三个字节开销。
constexpr int kAttHeaderBytes = 3;
// 蓝牙基础 UUID 后缀，用于识别 16 位短 UUID。
const QString kBluetoothBaseUuidSuffix = QStringLiteral("-0000-1000-8000-00805F9B34FB");

// Nordic UART 服务及其收发特征。
const QBluetoothUuid kNordicUartServiceUuid(QUuid(QStringLiteral("6e400001-b5a3-f393-e0a9-e50e24dcca9e")));
const QBluetoothUuid kNordicUartRxUuid(QUuid(QStringLiteral("6e400003-b5a3-f393-e0a9-e50e24dcca9e")));
const QBluetoothUuid kNordicUartTxUuid(QUuid(QStringLiteral("6e400002-b5a3-f393-e0a9-e50e24dcca9e")));
// 常见 0xFFE0 透传服务及其单一收发特征。
const QBluetoothUuid kSerialServiceUuid(static_cast<quint16>(0xFFE0));
const QBluetoothUuid kSerialCharacteristicUuid(static_cast<quint16>(0xFFE1));

/*****************************************************
函数名称：QString shortUuidText(const QString& uuidText)
入口参数：uuidText为完整 UUID 文本
出口参数：16 位 UUID 返回四位十六进制，其他返回完整 UUID
函数功能：生成特征与服务名称缺失时的短 UUID 显示文本
*****************************************************/
QString shortUuidText(const QString& uuidText)
{
    QString text = uuidText;
    text.remove(QLatin1Char('{'));
    text.remove(QLatin1Char('}'));
    text = text.toUpper();

    constexpr int uuidTextLength = 36;
    constexpr int shortUuidOffset = 4;
    constexpr int shortUuidLength = 4;
    if (text.size() == uuidTextLength
        && text.startsWith(QStringLiteral("0000"))
        && text.endsWith(kBluetoothBaseUuidSuffix))
    {
        return text.mid(shortUuidOffset, shortUuidLength);
    }

    return text;
}
}

/*****************************************************
函数名称：BleController::BleController(QObject* parent)
入口参数：parent为父对象
出口参数：无
函数功能：初始化 BLE 控制器、节流计时器、清理计时器和断帧计时器
*****************************************************/
BleController::BleController(QObject* parent)
    : QObject(parent)
{
    _connectTimeoutTimer.setSingleShot(true);
    connect(&_connectTimeoutTimer, &QTimer::timeout, this, &BleController::handleConnectionTimeout);

    _frameTimer.setSingleShot(true);
    connect(&_frameTimer, &QTimer::timeout, this, &BleController::flushReceivedFrame);

    _portsEmitTimer.setSingleShot(true);
    connect(&_portsEmitTimer, &QTimer::timeout, this, &BleController::handlePortsEmitTimeout);

    connect(&_pruneTimer, &QTimer::timeout, this, &BleController::handlePruneTimeout);
    _pruneTimer.setInterval(kPruneIntervalMilliseconds);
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
函数名称：QString BleController::deviceDescriptionOf(const QBluetoothDeviceInfo& info, const QString& id) const
入口参数：info为扫描到的设备信息，id为设备编号
出口参数：设备显示描述
函数功能：组合设备名称与信号强度用于界面显示
*****************************************************/
QString BleController::deviceDescriptionOf(const QBluetoothDeviceInfo& info, const QString& id) const
{
    const QString name = info.name().trimmed();
    QString displayName = name;
    if (displayName.isEmpty())
    {
        QString address = info.address().toString();
        if (address.isEmpty())
        {
            address = id;
        }
        displayName = QStringLiteral("Bluetooth %1").arg(address);
    }

    const int rssi = info.rssi();
    if (rssi == 0)
    {
        return displayName;
    }

    return QStringLiteral("%1    %2 dBm").arg(displayName).arg(rssi);
}

/*****************************************************
函数名称：void BleController::setAutoScan(bool enabled)
入口参数：enabled为是否持续自动扫描
出口参数：无
函数功能：开启或关闭自动扫描，连接期间暂不扫描
*****************************************************/
void BleController::setAutoScan(bool enabled)
{
    if (_autoScan == enabled)
    {
        return;
    }

    _autoScan = enabled;
    if (!enabled)
    {
        stopScanning();
        return;
    }

    // 连接期间不扫描，断开后会自动恢复。
    if (_connected || _connecting)
    {
        return;
    }

    beginScanning(false);
}

/*****************************************************
函数名称：void BleController::startScan()
入口参数：无
出口参数：无
函数功能：清空设备列表并重新扫描，用于界面刷新按钮
*****************************************************/
void BleController::startScan()
{
    if (_connected || _connecting)
    {
        return;
    }

    beginScanning(true);
}

/*****************************************************
函数名称：void BleController::beginScanning(bool clearDevices)
入口参数：clearDevices为是否先清空设备缓存与列表
出口参数：无
函数功能：按自动扫描设置启动扫描，已在扫描时只保留列表更新
*****************************************************/
void BleController::beginScanning(bool clearDevices)
{
    ensureDiscoveryAgent();

    if (clearDevices)
    {
        _deviceIds.clear();
        _deviceDescriptions.clear();
        _cachedDevices.clear();
        _deviceLastSeen.clear();
        _portsDirty = true;
        flushPortsUpdate();
    }

    _pruneTimer.start();
    if (_discoveryAgent->isActive())
    {
        return;
    }

    // 自动扫描使用无限时长，手动扫描使用固定时长。
    _discoveryAgent->setLowEnergyDiscoveryTimeout(_autoScan ? 0 : kScanTimeoutMilliseconds);
    _scanning = true;
    emit scanStateChanged(true);
    _discoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
}

/*****************************************************
函数名称：void BleController::stopScanning()
入口参数：无
出口参数：无
函数功能：停止扫描并结束扫描状态
*****************************************************/
void BleController::stopScanning()
{
    _pruneTimer.stop();
    _scanning = false;
    if (_discoveryAgent && _discoveryAgent->isActive())
    {
        _discoveryAgent->stop();
    }
    emit scanStateChanged(false);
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
函数功能：设备信息变化时刷新缓存与描述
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
函数功能：更新设备缓存与最后出现时间并按节流发布列表
*****************************************************/
void BleController::addOrUpdateDevice(const QBluetoothDeviceInfo& info)
{
    const QString id = deviceIdOf(info);
    if (id.isEmpty())
    {
        return;
    }

    _cachedDevices.insert(id, info);
    _deviceLastSeen.insert(id, QDateTime::currentMSecsSinceEpoch());
    markPortsChanged();
}

/*****************************************************
函数名称：void BleController::markPortsChanged()
入口参数：无
出口参数：无
函数功能：标记设备列表变化，并将发布频率限制在每秒一次
*****************************************************/
void BleController::markPortsChanged()
{
    _portsDirty = true;
    if (_portsEmitTimer.isActive())
    {
        return;
    }

    flushPortsUpdate();
    _portsEmitTimer.start(kPortsEmitIntervalMilliseconds);
}

/*****************************************************
函数名称：void BleController::handlePortsEmitTimeout()
入口参数：无
出口参数：无
函数功能：节流窗口结束后发布累积的设备列表变化
*****************************************************/
void BleController::handlePortsEmitTimeout()
{
    if (!_portsDirty)
    {
        return;
    }

    flushPortsUpdate();
    _portsEmitTimer.start(kPortsEmitIntervalMilliseconds);
}

/*****************************************************
函数名称：void BleController::flushPortsUpdate()
入口参数：无
出口参数：无
函数功能：按信号强度从强到弱排序后发布设备列表
*****************************************************/
void BleController::flushPortsUpdate()
{
    _portsDirty = false;

    QStringList sortedIds = _cachedDevices.keys();
    std::sort(sortedIds.begin(), sortedIds.end(),
              [this](const QString& leftId, const QString& rightId) {
        int leftRssi = _cachedDevices.value(leftId).rssi();
        int rightRssi = _cachedDevices.value(rightId).rssi();
        if (leftRssi == 0)
        {
            leftRssi = -127;
        }
        if (rightRssi == 0)
        {
            rightRssi = -127;
        }
        if (leftRssi != rightRssi)
        {
            return leftRssi > rightRssi;
        }
        return leftId < rightId;
    });

    _deviceIds.clear();
    _deviceDescriptions.clear();
    for (const QString& id : sortedIds)
    {
        _deviceIds.append(id);
        _deviceDescriptions.append(deviceDescriptionOf(_cachedDevices.value(id), id));
    }

    emit portsUpdated(_deviceIds, _deviceDescriptions);
}

/*****************************************************
函数名称：void BleController::pruneDevices()
入口参数：无
出口参数：无
函数功能：清理长时间未再出现的设备，保留正在连接的设备
*****************************************************/
void BleController::pruneDevices()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    bool changed = false;
    for (auto it = _deviceLastSeen.begin(); it != _deviceLastSeen.end();)
    {
        const QString id = it.key();
        if (id == _activeDeviceId)
        {
            ++it;
            continue;
        }

        if (now - it.value() <= kDeviceExpireMilliseconds)
        {
            ++it;
            continue;
        }

        it = _deviceLastSeen.erase(it);
        _cachedDevices.remove(id);
        changed = true;
    }

    if (changed)
    {
        markPortsChanged();
    }
}

/*****************************************************
函数名称：void BleController::handlePruneTimeout()
入口参数：无
出口参数：无
函数功能：周期清理超时未出现的设备
*****************************************************/
void BleController::handlePruneTimeout()
{
    pruneDevices();
}

/*****************************************************
函数名称：void BleController::handleScanFinished()
入口参数：无
出口参数：无
函数功能：扫描结束后发布最新列表，自动扫描模式下立即重启
*****************************************************/
void BleController::handleScanFinished()
{
    _scanning = false;
    emit scanStateChanged(false);
    _portsDirty = true;
    flushPortsUpdate();

    if (_autoScan && !_connected && !_connecting)
    {
        beginScanning(false);
    }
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
    _pruneTimer.stop();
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

    if (_controller != nullptr || _connected || _connecting)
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
    _connecting = true;
    _discoveryFinalized = false;
    _serviceEnumerationFinished = false;
    _pendingServiceDiscoveries = 0;
    _discoveredServices.clear();

    // 连接期间停止扫描，保证连接过程稳定。
    stopScanning();

    _controller = QLowEnergyController::createCentral(info, this);
    if (_controller == nullptr)
    {
        emit errorOccurred(QStringLiteral("无法创建 BLE 连接"));
        _connecting = false;
        _activeDeviceId.clear();
        _activeDeviceName.clear();
        if (_autoScan)
        {
            beginScanning(false);
        }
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
函数功能：服务枚举结束后为每个服务创建对象并发现详情
*****************************************************/
void BleController::handleServiceDiscoveryFinished()
{
    _serviceEnumerationFinished = true;
    if (_controller == nullptr)
    {
        return;
    }

    for (const QBluetoothUuid& serviceUuid : _discoveredServices)
    {
        const QString serviceKey = serviceUuid.toString();
        if (_serviceByUuid.contains(serviceKey))
        {
            continue;
        }

        QLowEnergyService* service = _controller->createServiceObject(serviceUuid, this);
        if (service == nullptr)
        {
            continue;
        }

        _serviceByUuid.insert(serviceKey, service);
        _serviceList.append(service);
        ++_pendingServiceDiscoveries;
        connect(service, &QLowEnergyService::stateChanged, this,
                [this, service](QLowEnergyService::ServiceState state) {
            handleServiceStateChanged(service, state);
        });
        connect(service, &QLowEnergyService::errorOccurred, this,
                [this, service](QLowEnergyService::ServiceError error) {
            handleServiceError(service, error);
        });
        connect(service, &QLowEnergyService::characteristicChanged, this,
                [this, serviceKey](const QLowEnergyCharacteristic& characteristic, const QByteArray& value) {
            handleNotification(serviceKey, characteristic, value);
        });
        service->discoverDetails();
    }

    maybeFinalizeServiceDiscovery();
}

/*****************************************************
函数名称：void BleController::handleServiceStateChanged(QLowEnergyService* service, QLowEnergyService::ServiceState state)
入口参数：service为服务对象，state为服务状态
出口参数：无
函数功能：服务详情发现完成后收集特征并推进连接流程
*****************************************************/
void BleController::handleServiceStateChanged(QLowEnergyService* service,
                                              QLowEnergyService::ServiceState state)
{
    if (service == nullptr)
    {
        return;
    }

    if (state == QLowEnergyService::RemoteServiceDiscovered)
    {
        // 同一服务只收集一次特征，避免重复行。
        if (!_finishedServiceDiscoveries.contains(service))
        {
            collectServiceCharacteristics(service);
            finishServiceDiscovery(service);
        }
        return;
    }

    if (state == QLowEnergyService::RemoteService)
    {
        finishServiceDiscovery(service);
    }
}

/*****************************************************
函数名称：void BleController::handleServiceError(QLowEnergyService* service, QLowEnergyService::ServiceError error)
入口参数：service为服务对象，error为服务错误码
出口参数：无
函数功能：发布服务操作错误，详情发现失败时跳过该服务
*****************************************************/
void BleController::handleServiceError(QLowEnergyService* service, QLowEnergyService::ServiceError error)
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

    // 详情尚未发现完成时说明该服务不可用，跳过继续等待其他服务。
    if (service != nullptr && !_finishedServiceDiscoveries.contains(service)
        && service->state() != QLowEnergyService::RemoteServiceDiscovered)
    {
        finishServiceDiscovery(service);
    }
}

/*****************************************************
函数名称：void BleController::finishServiceDiscovery(QLowEnergyService* service)
入口参数：service为已完成详情发现的服务
出口参数：无
函数功能：记录服务处理完成并检查是否可以进行默认特征选择
*****************************************************/
void BleController::finishServiceDiscovery(QLowEnergyService* service)
{
    if (service == nullptr || _finishedServiceDiscoveries.contains(service))
    {
        return;
    }

    _finishedServiceDiscoveries.insert(service);
    if (_pendingServiceDiscoveries > 0)
    {
        --_pendingServiceDiscoveries;
    }
    maybeFinalizeServiceDiscovery();
}

/*****************************************************
函数名称：void BleController::collectServiceCharacteristics(QLowEnergyService* service)
入口参数：service为已完成详情发现的服务
出口参数：无
函数功能：把服务下的全部特征加入界面特征列表
*****************************************************/
void BleController::collectServiceCharacteristics(QLowEnergyService* service)
{
    if (service == nullptr)
    {
        return;
    }

    const QString serviceUuidText = service->serviceUuid().toString();
    const QString serviceName = service->serviceName().isEmpty()
        ? shortUuidText(serviceUuidText)
        : service->serviceName();

    for (const QLowEnergyCharacteristic& characteristic : service->characteristics())
    {
        BleCharacteristicInfo info;
        info.serviceUuid = serviceUuidText;
        info.serviceName = serviceName;
        info.uuid = characteristic.uuid().toString();
        const QString characteristicName = characteristic.name();
        info.name = characteristicName.isEmpty() ? shortUuidText(info.uuid) : characteristicName;

        const QLowEnergyCharacteristic::PropertyTypes properties = characteristic.properties();
        info.canNotify = properties.testFlag(QLowEnergyCharacteristic::Notify)
            || properties.testFlag(QLowEnergyCharacteristic::Indicate);
        info.canWrite = properties.testFlag(QLowEnergyCharacteristic::Write)
            || properties.testFlag(QLowEnergyCharacteristic::WriteNoResponse);

        _characteristics.append(info);
        _characteristicByKey.insert(characteristicKey(info.serviceUuid, info.uuid), characteristic);
    }
}

/*****************************************************
函数名称：void BleController::maybeFinalizeServiceDiscovery()
入口参数：无
出口参数：无
函数功能：全部服务处理完成后进入默认特征选择
*****************************************************/
void BleController::maybeFinalizeServiceDiscovery()
{
    if (!_serviceEnumerationFinished || _pendingServiceDiscoveries > 0)
    {
        return;
    }

    finalizeServiceDiscovery();
}

/*****************************************************
函数名称：void BleController::finalizeServiceDiscovery()
入口参数：无
出口参数：无
函数功能：自动选择默认收发特征并使能接收通知
*****************************************************/
void BleController::finalizeServiceDiscovery()
{
    if (_discoveryFinalized)
    {
        return;
    }

    _discoveryFinalized = true;
    _connecting = false;
    _connectTimeoutTimer.stop();
    _connected = true;

    BleCharacteristicInfo defaultRx;
    BleCharacteristicInfo defaultTx;
    const bool foundDefault = selectDefaultCharacteristics(defaultRx, defaultTx);
    if (foundDefault)
    {
        applyRxEnabled(defaultRx.serviceUuid, defaultRx.uuid, true);
        applyTxCharacteristic(defaultTx.serviceUuid, defaultTx.uuid);
    }

    emit gattUpdated(_characteristics);
    emit connectionStateChanged(true,
                                QStringLiteral("BLE %1 (%2)").arg(_activeDeviceName, _activeDeviceId));
    if (!foundDefault)
    {
        emit errorOccurred(QStringLiteral("未自动识别收发特征，请在特征面板中选择 Rx/Tx"));
    }
}

/*****************************************************
函数名称：bool BleController::selectDefaultCharacteristics(BleCharacteristicInfo& rx, BleCharacteristicInfo& tx) const
入口参数：rx为输出的接收特征，tx为输出的发送特征
出口参数：是否找到可用的默认收发特征
函数功能：按 Nordic、0xFFE0、通用顺序选择默认收发特征
*****************************************************/
bool BleController::selectDefaultCharacteristics(BleCharacteristicInfo& rx,
                                                 BleCharacteristicInfo& tx) const
{
    // 优先 Nordic UART 服务的固定收发特征。
    const BleCharacteristicInfo nordicRx = findCharacteristic(kNordicUartServiceUuid.toString(),
                                                              kNordicUartRxUuid.toString());
    const BleCharacteristicInfo nordicTx = findCharacteristic(kNordicUartServiceUuid.toString(),
                                                              kNordicUartTxUuid.toString());
    if (!nordicRx.uuid.isEmpty() && nordicRx.canNotify
        && !nordicTx.uuid.isEmpty() && nordicTx.canWrite)
    {
        rx = nordicRx;
        tx = nordicTx;
        return true;
    }

    // 其次尝试常见的 0xFFE0 透传服务，收发使用同一特征。
    const BleCharacteristicInfo serial = findCharacteristic(kSerialServiceUuid.toString(),
                                                            kSerialCharacteristicUuid.toString());
    if (!serial.uuid.isEmpty() && serial.canNotify && serial.canWrite)
    {
        rx = serial;
        tx = serial;
        return true;
    }

    // 最后取第一个同时具备通知与写入特征的服务。
    QStringList serviceOrder;
    for (const BleCharacteristicInfo& info : _characteristics)
    {
        if (!serviceOrder.contains(info.serviceUuid))
        {
            serviceOrder.append(info.serviceUuid);
        }
    }

    for (const QString& serviceUuid : serviceOrder)
    {
        BleCharacteristicInfo candidateRx;
        BleCharacteristicInfo candidateTx;
        for (const BleCharacteristicInfo& info : _characteristics)
        {
            if (info.serviceUuid != serviceUuid)
            {
                continue;
            }
            if (candidateRx.uuid.isEmpty() && info.canNotify)
            {
                candidateRx = info;
            }
            if (candidateTx.uuid.isEmpty() && info.canWrite)
            {
                candidateTx = info;
            }
        }

        if (!candidateRx.uuid.isEmpty() && !candidateTx.uuid.isEmpty())
        {
            rx = candidateRx;
            tx = candidateTx;
            return true;
        }
    }

    rx = BleCharacteristicInfo();
    tx = BleCharacteristicInfo();
    return false;
}

/*****************************************************
函数名称：BleCharacteristicInfo BleController::findCharacteristic(const QString& serviceUuid, const QString& characteristicUuid) const
入口参数：serviceUuid为服务UUID，characteristicUuid为特征UUID
出口参数：匹配的特征信息，未找到时返回空结构
函数功能：按服务与特征 UUID 查找特征信息
*****************************************************/
BleCharacteristicInfo BleController::findCharacteristic(const QString& serviceUuid,
                                                        const QString& characteristicUuid) const
{
    for (const BleCharacteristicInfo& info : _characteristics)
    {
        if (info.serviceUuid == serviceUuid && info.uuid == characteristicUuid)
        {
            return info;
        }
    }

    return BleCharacteristicInfo();
}

/*****************************************************
函数名称：QString BleController::characteristicKey(const QString& serviceUuid, const QString& characteristicUuid) const
入口参数：serviceUuid为服务UUID，characteristicUuid为特征UUID
出口参数：特征缓存键
函数功能：组合服务与特征 UUID 生成唯一键
*****************************************************/
QString BleController::characteristicKey(const QString& serviceUuid,
                                         const QString& characteristicUuid) const
{
    return QStringLiteral("%1|%2").arg(serviceUuid, characteristicUuid);
}

/*****************************************************
函数名称：QLowEnergyService* BleController::serviceForUuid(const QString& serviceUuid) const
入口参数：serviceUuid为服务UUID字符串
出口参数：对应的服务对象，未找到返回空
函数功能：按 UUID 字符串查找服务对象
*****************************************************/
QLowEnergyService* BleController::serviceForUuid(const QString& serviceUuid) const
{
    if (serviceUuid.isEmpty())
    {
        return nullptr;
    }

    return _serviceByUuid.value(serviceUuid, nullptr);
}

/*****************************************************
函数名称：void BleController::setRxEnabled(const QString& serviceUuid, const QString& characteristicUuid, bool enabled)
入口参数：serviceUuid为服务UUID，characteristicUuid为特征UUID，enabled为是否接收
出口参数：无
函数功能：按用户选择使能或关闭指定特征的接收通知
*****************************************************/
void BleController::setRxEnabled(const QString& serviceUuid,
                                 const QString& characteristicUuid,
                                 bool enabled)
{
    if (!_connected)
    {
        emit errorOccurred(QStringLiteral("BLE 未连接"));
        return;
    }

    if (!applyRxEnabled(serviceUuid, characteristicUuid, enabled))
    {
        return;
    }

    emit gattUpdated(_characteristics);
}

/*****************************************************
函数名称：bool BleController::applyRxEnabled(const QString& serviceUuid, const QString& characteristicUuid, bool enabled)
入口参数：serviceUuid为服务UUID，characteristicUuid为特征UUID，enabled为是否接收
出口参数：是否成功提交通知配置
函数功能：写入 CCCD 使能或关闭接收通知并同步界面标志
*****************************************************/
bool BleController::applyRxEnabled(const QString& serviceUuid,
                                   const QString& characteristicUuid,
                                   bool enabled)
{
    const QString key = characteristicKey(serviceUuid, characteristicUuid);
    const QLowEnergyCharacteristic characteristic = _characteristicByKey.value(key);
    QLowEnergyService* service = serviceForUuid(serviceUuid);
    if (!characteristic.isValid() || service == nullptr)
    {
        emit errorOccurred(QStringLiteral("BLE 特征不可用"));
        return false;
    }

    const QLowEnergyDescriptor configurationDescriptor = characteristic.descriptor(
        QBluetoothUuid(QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration));
    if (!configurationDescriptor.isValid())
    {
        emit errorOccurred(QStringLiteral("所选特征不支持通知配置"));
        return false;
    }

    // 特性支持Notify时使用通知，否则使用指示。
    QByteArray configurationData = QLowEnergyCharacteristic::CCCDDisable;
    if (enabled)
    {
        configurationData = characteristic.properties().testFlag(QLowEnergyCharacteristic::Notify)
            ? QLowEnergyCharacteristic::CCCDEnableNotification
            : QLowEnergyCharacteristic::CCCDEnableIndication;
    }
    service->writeDescriptor(configurationDescriptor, configurationData);

    // 接收可多选，按特征键记录当前使能状态。
    if (enabled)
    {
        if (!_rxKeys.contains(key))
        {
            _rxKeys.append(key);
        }
    }
    else
    {
        _rxKeys.removeAll(key);
    }

    for (BleCharacteristicInfo& info : _characteristics)
    {
        if (info.serviceUuid == serviceUuid && info.uuid == characteristicUuid)
        {
            info.rxEnabled = enabled;
        }
    }

    return true;
}

/*****************************************************
函数名称：void BleController::setTxCharacteristic(const QString& serviceUuid, const QString& characteristicUuid)
入口参数：serviceUuid为服务UUID，characteristicUuid为特征UUID，传空表示不发送
出口参数：无
函数功能：设置当前发送特征并通知界面刷新
*****************************************************/
void BleController::setTxCharacteristic(const QString& serviceUuid, const QString& characteristicUuid)
{
    applyTxCharacteristic(serviceUuid, characteristicUuid);
    emit gattUpdated(_characteristics);
}

/*****************************************************
函数名称：void BleController::applyTxCharacteristic(const QString& serviceUuid, const QString& characteristicUuid)
入口参数：serviceUuid为服务UUID，characteristicUuid为特征UUID，传空表示不发送
出口参数：无
函数功能：切换发送特征并同步界面标志
*****************************************************/
void BleController::applyTxCharacteristic(const QString& serviceUuid,
                                          const QString& characteristicUuid)
{
    const bool clearTx = serviceUuid.isEmpty() || characteristicUuid.isEmpty();
    _txKey = clearTx ? QString() : characteristicKey(serviceUuid, characteristicUuid);
    _txServiceUuid = clearTx ? QString() : serviceUuid;
    _txCharacteristic = clearTx ? QLowEnergyCharacteristic()
                                : _characteristicByKey.value(_txKey);

    for (BleCharacteristicInfo& info : _characteristics)
    {
        info.txSelected = !clearTx && info.serviceUuid == serviceUuid
            && info.uuid == characteristicUuid;
    }
}

/*****************************************************
函数名称：void BleController::handleNotification(const QString& serviceUuid, const QLowEnergyCharacteristic& characteristic, const QByteArray& value)
入口参数：serviceUuid为服务UUID，characteristic为触发通知的特征，value为通知数据
出口参数：无
函数功能：仅处理已使能接收的特征数据并交给断帧逻辑
*****************************************************/
void BleController::handleNotification(const QString& serviceUuid,
                                       const QLowEnergyCharacteristic& characteristic,
                                       const QByteArray& value)
{
    if (!_connected || value.isEmpty())
    {
        return;
    }

    const QString key = characteristicKey(serviceUuid, characteristic.uuid().toString());
    if (!_rxKeys.contains(key))
    {
        return;
    }

    handleReceivedBytes(value);
}

/*****************************************************
函数名称：void BleController::handleReceivedBytes(const QByteArray& value)
入口参数：value为接收到的字节数据
出口参数：无
函数功能：按与串口一致的静默断帧规则聚合接收数据
*****************************************************/
void BleController::handleReceivedBytes(const QByteArray& value)
{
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
函数功能：按当前 MTU 分包写入用户选择的发送特征
*****************************************************/
bool BleController::writeData(const QByteArray& data)
{
    if (!_connected)
    {
        emit errorOccurred(QStringLiteral("BLE 未连接"));
        return false;
    }

    if (data.isEmpty())
    {
        emit errorOccurred(QStringLiteral("发送数据不能为空"));
        return false;
    }

    QLowEnergyService* service = serviceForUuid(_txServiceUuid);
    if (_txKey.isEmpty() || service == nullptr || !_txCharacteristic.isValid())
    {
        emit errorOccurred(QStringLiteral("未选择 Tx 特征"));
        return false;
    }

    const int mtu = _controller ? _controller->mtu() : 0;
    const int chunkBytes = qMax(kMinimumWriteChunkBytes, mtu - kAttHeaderBytes);
    const QLowEnergyService::WriteMode writeMode =
        _txCharacteristic.properties().testFlag(QLowEnergyCharacteristic::WriteNoResponse)
        ? QLowEnergyService::WriteWithoutResponse
        : QLowEnergyService::WriteWithResponse;

    qsizetype offset = 0;
    while (offset < data.size())
    {
        const QByteArray chunk = data.mid(offset, chunkBytes);
        service->writeCharacteristic(_txCharacteristic, chunk, writeMode);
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
函数功能：发布控制器错误并断开连接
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
函数功能：设备断开后清理连接并给出提示
*****************************************************/
void BleController::handleControllerDisconnected()
{
    const bool wasConnected = _connected;
    const bool wasConnecting = _connecting;
    releaseConnection();
    if (wasConnected || wasConnecting)
    {
        emit errorOccurred(QStringLiteral("BLE 设备已断开"));
    }
}

/*****************************************************
函数名称：void BleController::releaseServices()
入口参数：无
出口参数：无
函数功能：断开信号并延迟释放全部服务对象
*****************************************************/
void BleController::releaseServices()
{
    for (QLowEnergyService* service : _serviceList)
    {
        if (service == nullptr)
        {
            continue;
        }
        disconnect(service, nullptr, this, nullptr);
        service->deleteLater();
    }

    _serviceList.clear();
    _serviceByUuid.clear();
    _characteristicByKey.clear();
    _finishedServiceDiscoveries.clear();
    _characteristics.clear();
    _rxKeys.clear();
    _txKey.clear();
    _txServiceUuid.clear();
    _txCharacteristic = QLowEnergyCharacteristic();
    _pendingServiceDiscoveries = 0;
    _serviceEnumerationFinished = false;
    _discoveryFinalized = false;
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
函数功能：清空接收缓冲与服务、发布断开状态并按需恢复扫描
*****************************************************/
void BleController::releaseConnection()
{
    _connectTimeoutTimer.stop();
    flushReceivedFrame();
    releaseServices();
    releaseController();
    _connected = false;
    _connecting = false;
    _discoveredServices.clear();
    _activeDeviceId.clear();
    _activeDeviceName.clear();

    emit gattUpdated(_characteristics);
    emit connectionStateChanged(false, QStringLiteral("未连接"));

    // 断开后若仍开启自动扫描则恢复扫描。
    if (_autoScan)
    {
        beginScanning(false);
    }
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
