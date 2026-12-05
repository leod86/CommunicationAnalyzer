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
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QUuid>

#include "communication/BleTypes.h"

class BleController final : public QObject
{
    Q_OBJECT

public:
    // 创建 BLE 控制器。
    explicit BleController(QObject* parent = nullptr);
    // 释放 BLE 控制器并断开当前连接。
    ~BleController() override;

public slots:
    // 清空设备列表并重新扫描。
    void startScan();
    // 开启或关闭持续自动扫描。
    void setAutoScan(bool enabled);
    // 连接指定编号的 BLE 设备。
    void openDevice(const QString& id);
    // 断开当前 BLE 连接。
    void closeDevice();
    // 向当前发送特征写入数据。
    bool writeData(const QByteArray& data);
    // 设置接收数据的断帧等待时间。
    void setFrameTimeout(int milliseconds);
    // 使能或关闭指定特征的接收通知。
    void setRxEnabled(const QString& serviceUuid, const QString& characteristicUuid, bool enabled);
    // 设置当前发送特征，参数为空表示不使用发送特征。
    void setTxCharacteristic(const QString& serviceUuid, const QString& characteristicUuid);

signals:
    // 通知界面更新 BLE 设备编号和设备描述。
    void portsUpdated(const QStringList& ids, const QStringList& descriptions);
    // 通知界面当前扫描状态。
    void scanStateChanged(bool scanning);
    // 通知界面更新连接状态。
    void connectionStateChanged(bool connected, const QString& description);
    // 通知界面更新可选特征列表。
    void gattUpdated(const QList<BleCharacteristicInfo>& characteristics);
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
    // 服务枚举结束后开始逐个发现服务详情。
    void handleServiceDiscoveryFinished();
    // 处理连接超时。
    void handleConnectionTimeout();
    // 处理设备列表节流发送超时。
    void handlePortsEmitTimeout();
    // 处理过期设备清理。
    void handlePruneTimeout();
    // 断帧计时结束后发布完整接收帧。
    void flushReceivedFrame();

private:
    // 创建扫描代理并连接扫描事件。
    void ensureDiscoveryAgent();
    // 按需启动扫描，可选择先清空设备列表。
    void beginScanning(bool clearDevices);
    // 停止扫描并结束扫描状态。
    void stopScanning();
    // 计算设备的稳定编号。
    QString deviceIdOf(const QBluetoothDeviceInfo& info) const;
    // 生成设备的显示描述，包含信号强度。
    QString deviceDescriptionOf(const QBluetoothDeviceInfo& info, const QString& id) const;
    // 更新设备缓存与最后出现时间。
    void addOrUpdateDevice(const QBluetoothDeviceInfo& info);
    // 标记设备列表变化并按一秒窗口节流发布。
    void markPortsChanged();
    // 按信号强度排序后立即发布设备列表。
    void flushPortsUpdate();
    // 清理超时未出现的设备。
    void pruneDevices();
    // 处理单个服务的详情发现结果。
    void handleServiceStateChanged(QLowEnergyService* service, QLowEnergyService::ServiceState state);
    // 处理单个服务的操作错误。
    void handleServiceError(QLowEnergyService* service, QLowEnergyService::ServiceError error);
    // 记录服务详情发现完成，必要时结束连接流程。
    void finishServiceDiscovery(QLowEnergyService* service);
    // 收集指定服务的特征信息。
    void collectServiceCharacteristics(QLowEnergyService* service);
    // 全部服务详情处理完成后进行默认特征选择。
    void maybeFinalizeServiceDiscovery();
    // 自动选择默认收发特征并发布连接成功状态。
    void finalizeServiceDiscovery();
    // 按 Nordic、0xFFE0、通用顺序选择默认收发特征。
    bool selectDefaultCharacteristics(BleCharacteristicInfo& rx, BleCharacteristicInfo& tx) const;
    // 按服务与特征 UUID 查找特征信息。
    BleCharacteristicInfo findCharacteristic(const QString& serviceUuid,
                                            const QString& characteristicUuid) const;
    // 使能或关闭指定特征的通知。
    bool applyRxEnabled(const QString& serviceUuid, const QString& characteristicUuid, bool enabled);
    // 切换当前发送特征并同步界面标志。
    void applyTxCharacteristic(const QString& serviceUuid, const QString& characteristicUuid);
    // 解析指定特征的通知数据。
    void handleNotification(const QString& serviceUuid,
                            const QLowEnergyCharacteristic& characteristic,
                            const QByteArray& value);
    // 按静默断帧规则聚合接收数据。
    void handleReceivedBytes(const QByteArray& value);
    // 释放全部服务对象。
    void releaseServices();
    // 释放当前控制器并断开连接。
    void releaseController();
    // 断开并清理连接状态。
    void releaseConnection();
    // 生成特征缓存键。
    QString characteristicKey(const QString& serviceUuid, const QString& characteristicUuid) const;
    // 查找指定 UUID 字符串对应的服务对象。
    QLowEnergyService* serviceForUuid(const QString& serviceUuid) const;
    // 将 BleController 枚举错误转换为中文提示。
    QString scanErrorMessage(QBluetoothDeviceDiscoveryAgent::Error error) const;
    // 将控制器错误码转换为中文提示。
    QString controllerErrorMessage(QLowEnergyController::Error error) const;

    QBluetoothDeviceDiscoveryAgent* _discoveryAgent{nullptr};
    QLowEnergyController* _controller{nullptr};
    QList<QLowEnergyService*> _serviceList;
    QHash<QString, QLowEnergyService*> _serviceByUuid;
    QHash<QString, QLowEnergyCharacteristic> _characteristicByKey;
    QSet<QLowEnergyService*> _finishedServiceDiscoveries;
    QList<BleCharacteristicInfo> _characteristics;
    QStringList _rxKeys;
    QString _txKey;
    QString _txServiceUuid;
    QLowEnergyCharacteristic _txCharacteristic;
    QHash<QString, QBluetoothDeviceInfo> _cachedDevices;
    QHash<QString, qint64> _deviceLastSeen;
    QList<QBluetoothUuid> _discoveredServices;
    QStringList _deviceIds;
    QStringList _deviceDescriptions;
    QTimer _connectTimeoutTimer;
    QTimer _frameTimer;
    QTimer _portsEmitTimer;
    QTimer _pruneTimer;
    QElapsedTimer _frameStartTimer;
    QByteArray _receiveBuffer;
    QString _activeDeviceId;
    QString _activeDeviceName;
    int _frameTimeoutMilliseconds{20};
    int _pendingServiceDiscoveries{0};
    bool _scanning{false};
    bool _connected{false};
    bool _connecting{false};
    bool _autoScan{false};
    bool _portsDirty{false};
    bool _serviceEnumerationFinished{false};
    bool _discoveryFinalized{false};
};

#endif // BLECONTROLLER_H
