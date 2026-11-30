#ifndef BLECONTROLLER_H
#define BLECONTROLLER_H

#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QBluetoothUuid>
#include <QByteArray>
#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QLowEnergyCharacteristic>
#include <QLowEnergyController>
#include <QLowEnergyDescriptor>
#include <QLowEnergyService>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QUuid>

class BleController final : public QObject
{
    Q_OBJECT

public:
    // 创建 BLE 控制器。
    explicit BleController(QObject* parent = nullptr);
    // 释放 BLE 控制器并断开当前连接。
    ~BleController() override;

public slots:
    // 开始扫描附近的低功耗蓝牙设备。
    void startScan();
    // 连接指定编号的 BLE 设备。
    void openDevice(const QString& id);
    // 断开当前 BLE 连接。
    void closeDevice();
    // 向当前 BLE 特征写入数据。
    bool writeData(const QByteArray& data);
    // 设置接收数据的断帧等待时间。
    void setFrameTimeout(int milliseconds);

signals:
    // 通知界面更新 BLE 设备编号和设备描述。
    void portsUpdated(const QStringList& ids, const QStringList& descriptions);
    // 通知界面当前扫描状态。
    void scanStateChanged(bool scanning);
    // 通知界面更新连接状态。
    void connectionStateChanged(bool connected, const QString& description);
    // 通知界面显示接收数据。
    void dataReceived(const QByteArray& data);
    // 通知界面接收原始字节，供协议解析使用。
    void rawDataReceived(const QByteArray& data);
    // 通知界面显示已发送数据。
    void dataSent(const QByteArray& data);
    // 通知界面显示 BLE 错误。
    void errorOccurred(const QString& message);

private slots:
    // 处理扫描到的新设备。
    void handleDeviceDiscovered(const QBluetoothDeviceInfo& info);
    // 处理扫描到的设备信息更新。
    void handleDeviceUpdated(const QBluetoothDeviceInfo& info, QBluetoothDeviceInfo::Fields updatedFields);
    // 处理扫描结束或取消。
    void handleScanFinished();
    // 处理扫描错误。
    void handleScanError(QBluetoothDeviceDiscoveryAgent::Error error);
    // 处理 BLE 控制器连接建立。
    void handleControllerConnected();
    // 处理 BLE 控制器连接断开。
    void handleControllerDisconnected();
    // 处理 BLE 控制器错误。
    void handleControllerError(QLowEnergyController::Error error);
    // 记录连接过程中发现的服务。
    void handleServiceDiscovered(const QBluetoothUuid& serviceUuid);
    // 服务枚举结束后开始选择可收发数据的服务。
    void handleServiceDiscoveryFinished();
    // 处理服务详情发现状态变化。
    void handleServiceStateChanged(QLowEnergyService::ServiceState state);
    // 处理服务操作错误。
    void handleServiceError(QLowEnergyService::ServiceError error);
    // 解析接收到的特征通知数据。
    void handleCharacteristicChanged(const QLowEnergyCharacteristic& characteristic,
                                     const QByteArray& value);
    // 处理连接超时。
    void handleConnectionTimeout();
    // 断帧计时结束后发布完整接收帧。
    void flushReceivedFrame();

private:
    // 服务选择阶段，按 Nordic UART、0xFFE0、通用遍历的顺序尝试。
    enum ServiceSelectionStage
    {
        NordicStage = 0,  // 优先尝试 Nordic UART 服务
        SerialStage = 1,  // 其次尝试 0xFFE0 透传服务
        GenericStage = 2  // 最后逐个服务查找可收发特征
    };

    // 创建扫描代理并连接扫描事件。
    void ensureDiscoveryAgent();
    // 计算设备的稳定编号。
    QString deviceIdOf(const QBluetoothDeviceInfo& info) const;
    // 生成设备的显示描述。
    QString deviceDescriptionOf(const QBluetoothDeviceInfo& info) const;
    // 将设备加入缓存和界面列表并通知界面。
    void addOrUpdateDevice(const QBluetoothDeviceInfo& info);
    // 释放当前服务对象。
    void releaseService();
    // 释放当前控制器并断开连接。
    void releaseController();
    // 断开并清理连接状态。
    void releaseConnection();
    // 按当前阶段尝试选择服务。
    void tryCurrentStage();
    // 进入下一个服务选择阶段。
    void advanceStage();
    // 创建指定服务对象并开始发现详情。
    void startServiceObject(const QBluetoothUuid& serviceUuid);
    // 在已知服务中查找 Nordic 或 0xFFE0 的收发特征。
    bool applyKnownCharacteristics();
    // 在通用服务中查找第一组可收发特征。
    bool applyGenericCharacteristics();
    // 使能通知并发布连接成功状态。
    void activateCharacteristics(const QLowEnergyCharacteristic& notifyCharacteristic,
                                 const QLowEnergyCharacteristic& writeCharacteristic);
    // 报告未找到可用特征并断开连接。
    void failServiceSelection();
    // 将 BleController 枚举错误转换为中文提示。
    QString scanErrorMessage(QBluetoothDeviceDiscoveryAgent::Error error) const;
    // 将控制器错误码转换为中文提示。
    QString controllerErrorMessage(QLowEnergyController::Error error) const;

    QBluetoothDeviceDiscoveryAgent* _discoveryAgent{nullptr};
    QLowEnergyController* _controller{nullptr};
    QLowEnergyService* _service{nullptr};
    QLowEnergyCharacteristic _notifyCharacteristic;
    QLowEnergyCharacteristic _writeCharacteristic;
    QHash<QString, QBluetoothDeviceInfo> _cachedDevices;
    QList<QBluetoothUuid> _discoveredServices;
    QStringList _deviceIds;
    QStringList _deviceDescriptions;
    QTimer _connectTimeoutTimer;
    QTimer _frameTimer;
    QElapsedTimer _frameStartTimer;
    QByteArray _receiveBuffer;
    QString _activeDeviceId;
    QString _activeDeviceName;
    int _frameTimeoutMilliseconds{20};
    int _selectionStage{NordicStage};
    int _genericServiceIndex{0};
    bool _scanning{false};
    bool _connected{false};
};

#endif // BLECONTROLLER_H
