#ifndef CONNECTIONCONTROLLER_H
#define CONNECTIONCONTROLLER_H

#include <QByteArray>
#include <QObject>
#include <QQmlEngine>
#include <QStringList>
#include <QVariantList>
#include <qqmlintegration.h>

#include "communication/BleTypes.h"

class QJSEngine;
class SerialController;
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
class BleController;
#endif

/*****************************************************
类名称：ConnectionController
类功能：持有串口与 BLE 通道控制器，向 QML 暴露连接工具栏所需的传输方式、
        端口、串口参数、断帧时间与 BLE 特征选择
*****************************************************/
class ConnectionController final : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Connection)
    QML_SINGLETON

    // 传输方式：0 串口，1 BLE，保存在 hardware/transport。
    Q_PROPERTY(int transport READ transport WRITE setTransport NOTIFY transportChanged FINAL)
    // 是否编译了 BLE 通道。
    Q_PROPERTY(bool bleAvailable READ bleAvailable CONSTANT FINAL)
    // 当前传输方式的端口列表，元素为 {id, text, tip}。
    Q_PROPERTY(QVariantList ports READ ports NOTIFY portsChanged FINAL)
    // 当前端口编号，串口存 hardware/port，BLE 存 hardware/bleDevice。
    Q_PROPERTY(QString currentPortId READ currentPortId WRITE setCurrentPortId NOTIFY currentPortIdChanged FINAL)
    // 波特率候选值。
    Q_PROPERTY(QStringList baudRates READ baudRates CONSTANT FINAL)
    // 当前波特率，保存在 hardware/baudRate。
    Q_PROPERTY(QString baudRate READ baudRate WRITE setBaudRate NOTIFY baudRateChanged FINAL)
    // 数据位，取 QSerialPort::DataBits 枚举值，保存在 hardware/dataBits。
    Q_PROPERTY(int dataBits READ dataBits WRITE setDataBits NOTIFY dataBitsChanged FINAL)
    // 校验位，取 QSerialPort::Parity 枚举值，保存在 hardware/parity。
    Q_PROPERTY(int parity READ parity WRITE setParity NOTIFY parityChanged FINAL)
    // 停止位，取 QSerialPort::StopBits 枚举值，保存在 hardware/stopBits。
    Q_PROPERTY(int stopBits READ stopBits WRITE setStopBits NOTIFY stopBitsChanged FINAL)
    // 数据位候选值，元素为 {text, value}。
    Q_PROPERTY(QVariantList dataBitsOptions READ dataBitsOptions CONSTANT FINAL)
    // 校验位候选值，元素为 {text, value}。
    Q_PROPERTY(QVariantList parityOptions READ parityOptions CONSTANT FINAL)
    // 停止位候选值，元素为 {text, value}。
    Q_PROPERTY(QVariantList stopBitsOptions READ stopBitsOptions CONSTANT FINAL)
    // 断帧等待时间（1~5000 毫秒），保存在 hardware/frameTimeout。
    Q_PROPERTY(int frameTimeout READ frameTimeout WRITE setFrameTimeout NOTIFY frameTimeoutChanged FINAL)
    // 当前通道是否已连接。
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged FINAL)
    // BLE 是否正在扫描。
    Q_PROPERTY(bool bleScanning READ bleScanning NOTIFY bleScanningChanged FINAL)
    // 状态栏文字。
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged FINAL)
    // 端口下拉展开期间置 true，挂起 BLE 列表刷新。
    Q_PROPERTY(bool holdPortList READ holdPortList WRITE setHoldPortList NOTIFY holdPortListChanged FINAL)
    // BLE 特征列表，元素为 {serviceUuid, serviceName, uuid, name, canNotify, canWrite, rxEnabled, txSelected}。
    Q_PROPERTY(QVariantList bleCharacteristics READ bleCharacteristics NOTIFY bleCharacteristicsChanged FINAL)

public:
    // 返回 QML 单例使用的唯一实例。
    static ConnectionController* create(QQmlEngine* engine, QJSEngine* scriptEngine);

    // 创建连接控制器，创建内部通道并完成信号连接。
    // 构造函数不提供默认参数：有默认构造时 QML 会绕过 create() 另建实例，导致界面与后端不是同一对象。
    explicit ConnectionController(QObject* parent);
    // 释放连接控制器与内部通道。
    ~ConnectionController() override;

    // 返回当前传输方式。
    int transport() const;
    // 设置传输方式并保存。
    void setTransport(int transport);

    // 返回是否编译了 BLE 通道。
    bool bleAvailable() const;

    // 返回当前端口列表。
    QVariantList ports() const;
    // 返回当前端口编号。
    QString currentPortId() const;
    // 设置当前端口编号并保存为首选设备。
    void setCurrentPortId(const QString& portId);

    // 返回波特率候选值。
    QStringList baudRates() const;
    // 返回当前波特率。
    QString baudRate() const;
    // 设置波特率并保存。
    void setBaudRate(const QString& baudRate);

    // 返回数据位、校验位与停止位。
    int dataBits() const;
    int parity() const;
    int stopBits() const;
    // 设置数据位、校验位与停止位并保存。
    void setDataBits(int dataBits);
    void setParity(int parity);
    void setStopBits(int stopBits);

    // 返回数据位、校验位与停止位候选值。
    QVariantList dataBitsOptions() const;
    QVariantList parityOptions() const;
    QVariantList stopBitsOptions() const;

    // 返回断帧等待时间。
    int frameTimeout() const;
    // 设置断帧等待时间并同步到两个通道。
    void setFrameTimeout(int frameTimeout);

    // 返回当前通道是否已连接。
    bool connected() const;
    // 返回 BLE 是否正在扫描。
    bool bleScanning() const;
    // 返回状态栏文字。
    QString statusText() const;

    // 返回端口下拉是否挂起列表刷新。
    bool holdPortList() const;
    // 设置端口下拉展开状态，释放时应用挂起的 BLE 列表。
    void setHoldPortList(bool hold);

    // 返回 BLE 特征列表。
    QVariantList bleCharacteristics() const;

    // 刷新端口列表或重新扫描 BLE 设备。
    Q_INVOKABLE void refresh();
    // 按当前连接状态请求打开或关闭通道。
    Q_INVOKABLE void toggleConnection();
    // 按当前传输方式发送数据。
    Q_INVOKABLE void send(const QByteArray& data);
    // 使能或关闭指定特征的接收通知。
    Q_INVOKABLE void setBleRx(const QString& serviceUuid, const QString& uuid, bool enabled);
    // 设置当前发送特征，参数为空表示不使用发送特征。
    Q_INVOKABLE void setBleTx(const QString& serviceUuid, const QString& uuid);

signals:
    // 传输方式变化信号。
    void transportChanged();
    // 端口列表变化信号。
    void portsChanged();
    // 当前端口编号变化信号。
    void currentPortIdChanged();
    // 波特率变化信号。
    void baudRateChanged();
    // 数据位变化信号。
    void dataBitsChanged();
    // 校验位变化信号。
    void parityChanged();
    // 停止位变化信号。
    void stopBitsChanged();
    // 断帧等待时间变化信号。
    void frameTimeoutChanged();
    // 连接状态变化信号。
    void connectedChanged();
    // BLE 扫描状态变化信号。
    void bleScanningChanged();
    // 状态栏文字变化信号。
    void statusTextChanged();
    // 端口下拉挂起状态变化信号。
    void holdPortListChanged();
    // BLE 特征列表变化信号。
    void bleCharacteristicsChanged();

    // 通知界面显示提示条：kind 取 info/success/warning/error。
    void notify(const QString& kind, const QString& title, const QString& text);
    // 通知界面显示接收数据。
    void dataReceived(const QByteArray& data);
    // 通知界面显示已发送数据。
    void dataSent(const QByteArray& data);
    // 转发原始接收字节，供协议解析模块使用。
    void rawDataReceived(const QByteArray& data);
    // 请求自动弹出 BLE 特征选择面板。
    void bleCharacteristicPanelRequested();

private:
    // 读取硬件参数与传输方式设置。
    void loadSettings();
    // 保存硬件参数与传输方式设置。
    void saveSettings();
    // 创建两个通道控制器并连接全部信号。
    void initializeConnections();

    // 按当前通道重建端口列表并保留选择。
    void rebuildPorts(bool resetCurrent);
    // 未连接时按当前通道刷新状态文字。
    void updateIdleStatus();
    // 更新状态栏文字。
    void setStatusText(const QString& text);
    // 更新 BLE 特征列表。
    void updateBleCharacteristics(const QVariantList& characteristics);
    // 记录当前通道的首选设备并保存。
    void storePreferredPort();

    // 处理串口列表更新。
    void handleSerialPortsUpdated(const QStringList& portNames, const QStringList& descriptions);
    // 处理 BLE 设备列表更新。
    void handleBlePortsUpdated(const QStringList& ids, const QStringList& descriptions);
    // 处理 BLE 扫描状态变化。
    void handleBleScanningChanged(bool scanning);
    // 处理通道连接状态变化。
    void handleConnectionStateChanged(bool connected, const QString& description);
    // 处理通道错误。
    void handleError(const QString& message);
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    // 处理 BLE 特征列表更新。
    void handleBleGattUpdated(const QList<BleCharacteristicInfo>& characteristics);
#endif

    SerialController* _serialController{nullptr}; // 串口通道控制器
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    BleController* _bleController{nullptr}; // BLE 通道控制器
#endif

    QStringList _portIds;            // 串口编号缓存
    QStringList _portDescriptions;   // 串口描述缓存
    QStringList _bleIds;             // BLE 设备编号缓存
    QStringList _bleDescriptions;    // BLE 设备描述缓存
    QVariantList _ports;             // 当前传输方式的端口列表
    QVariantList _dataBitsOptions;   // 数据位候选值
    QVariantList _parityOptions;     // 校验位候选值
    QVariantList _stopBitsOptions;   // 停止位候选值
    QVariantList _bleCharacteristics; // BLE 特征列表

    QString _currentPortId;       // 当前端口编号
    QString _preferredPortName;   // 首选串口名称
    QString _preferredBleDeviceId; // 首选 BLE 设备编号
    QString _baudRate{QStringLiteral("115200")}; // 当前波特率
    QString _statusText{QStringLiteral("未连接")}; // 状态栏文字

    int _transport{0};         // 当前传输方式
    int _dataBits{8};          // 数据位
    int _parity{0};            // 校验位
    int _stopBits{1};          // 停止位
    int _frameTimeout{20};     // 断帧等待时间

    bool _connected{false};    // 通道是否已连接
    bool _bleScanning{false};  // BLE 是否正在扫描
    bool _holdPortList{false}; // 端口下拉是否展开
    bool _bleRefreshPending{false};      // 是否存在挂起的 BLE 列表刷新
    bool _blePanelAutoShowPending{false}; // 是否需要自动弹出特征面板
};

#endif // CONNECTIONCONTROLLER_H
