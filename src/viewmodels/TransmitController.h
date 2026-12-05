#ifndef TRANSMITCONTROLLER_H
#define TRANSMITCONTROLLER_H

#include <QByteArray>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <qqmlintegration.h>

class ConnectionController;
class QJSEngine;
class QTimer;

/*****************************************************
类名称：TransmitController
类功能：单条发送与多字符串发送的后端，维护文本/HEX 输入、校验算法、结束符、
        连续发送定时器与 50 条预设，解析完成后交给连接控制器发送
*****************************************************/
class TransmitController final : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Transmit)
    QML_SINGLETON

    // 文本发送内容，与 HEX 输入实时互相同步。
    Q_PROPERTY(QString textInput READ textInput WRITE setTextInput NOTIFY textInputChanged FINAL)
    // HEX 发送内容，合法时每两个字符一组大写并用空格分隔。
    Q_PROPERTY(QString hexInput READ hexInput WRITE setHexInput NOTIFY hexInputChanged FINAL)
    // 当前发送类型是否为 HEX，保存在 transmit/hexMode。
    Q_PROPERTY(bool hexMode READ hexMode WRITE setHexMode NOTIFY hexModeChanged FINAL)
    // 校验算法：0 不追加，1 XOR8，2 SUM8，3 CRC16，保存在 transmit/checksum。
    Q_PROPERTY(int checksum READ checksum WRITE setChecksum NOTIFY checksumChanged FINAL)
    // 校验算法候选值，元素为 {text, value}。
    Q_PROPERTY(QVariantList checksumOptions READ checksumOptions CONSTANT FINAL)
    // 结束符序号：0 无，1 \n，2 \r\n，3 \r，保存在 transmit/suffix。
    Q_PROPERTY(int suffix READ suffix WRITE setSuffix NOTIFY suffixChanged FINAL)
    // 结束符候选值，元素为 {text, value}。
    Q_PROPERTY(QVariantList suffixOptions READ suffixOptions CONSTANT FINAL)
    // 连续发送间隔（毫秒），范围 10~600000，保存在 transmit/interval。
    Q_PROPERTY(int interval READ interval WRITE setInterval NOTIFY intervalChanged FINAL)
    // 是否正在连续发送。
    Q_PROPERTY(bool continuous READ continuous NOTIFY continuousChanged FINAL)
    // 是否满足发送条件：已连接且当前输入合法非空。
    Q_PROPERTY(bool canSend READ canSend NOTIFY canSendChanged FINAL)
    // 多字符串发送的 50 条预设，元素为 {mode, content, valid}。
    Q_PROPERTY(QVariantList quickItems READ quickItems NOTIFY quickItemsChanged FINAL)

public:
    // 返回 QML 单例使用的唯一实例。
    static TransmitController* create(QQmlEngine* engine, QJSEngine* scriptEngine);

    // 创建发送控制器，绑定连接控制器并读取发送选项。
    explicit TransmitController(ConnectionController* connection, QObject* parent = nullptr);
    // 释放控制器并停止连续发送定时器。
    ~TransmitController() override;

    // 返回文本发送内容。
    QString textInput() const;
    // 设置文本发送内容并同步 HEX 显示。
    void setTextInput(const QString& textInput);

    // 返回 HEX 发送内容。
    QString hexInput() const;
    // 设置 HEX 发送内容，非法字符不改变原内容，合法时同步文本显示。
    void setHexInput(const QString& hexInput);

    // 返回当前发送类型是否为 HEX。
    bool hexMode() const;
    // 设置发送类型并保存。
    void setHexMode(bool hexMode);

    // 返回校验算法。
    int checksum() const;
    // 设置校验算法并保存。
    void setChecksum(int checksum);

    // 返回校验算法候选值。
    QVariantList checksumOptions() const;

    // 返回结束符序号。
    int suffix() const;
    // 设置结束符序号并保存。
    void setSuffix(int suffix);

    // 返回结束符候选值。
    QVariantList suffixOptions() const;

    // 返回连续发送间隔。
    int interval() const;
    // 设置连续发送间隔，范围 10~600000，运行中立即生效。
    void setInterval(int interval);

    // 返回是否正在连续发送。
    bool continuous() const;

    // 返回是否满足发送条件。
    bool canSend() const;

    // 返回多字符串发送预设。
    QVariantList quickItems() const;

    // 按当前输入、校验算法与结束符发送一次数据。
    Q_INVOKABLE void send();
    // 启动或停止连续发送。
    Q_INVOKABLE void setContinuous(bool continuous);
    // 更新指定预设的类型与内容并保存。
    Q_INVOKABLE void setQuickItem(int index, int mode, const QString& content);
    // 返回指定预设的当前内容 {mode, content, valid}，供列表行创建时读取最新值。
    Q_INVOKABLE QVariantMap quickItem(int index) const;
    // 发送指定预设，同样追加校验与结束符。
    Q_INVOKABLE void sendQuick(int index);

signals:
    // 文本发送内容变化信号。
    void textInputChanged();
    // HEX 发送内容变化信号。
    void hexInputChanged();
    // 发送类型变化信号。
    void hexModeChanged();
    // 校验算法变化信号。
    void checksumChanged();
    // 结束符变化信号。
    void suffixChanged();
    // 连续发送间隔变化信号。
    void intervalChanged();
    // 连续发送状态变化信号。
    void continuousChanged();
    // 发送条件变化信号。
    void canSendChanged();
    // 多字符串预设变化信号。
    void quickItemsChanged();

    // 通知界面显示提示条：kind 取 info/success/warning/error。
    void notify(const QString& kind, const QString& title, const QString& text);

private:
    // 一条多字符串发送预设。
    struct QuickItem
    {
        int mode{0};          // 0 文本，1 HEX
        QString content;      // 输入内容
        bool valid{false};    // 内容是否可以作为发送数据
    };

    // 读取发送选项（含旧键兼容）。
    void loadSettings();
    // 保存发送类型、间隔、校验与结束符。
    void saveSettings() const;
    // 保存指定预设。
    void saveQuickItem(int index) const;
    // 按连接状态与输入合法性刷新可发送标记。
    void updateCanSend();
    // 停止连续发送并可选通知界面。
    void stopContinuous(bool notifyUser);
    // 按文本或 HEX 模式解析输入内容。
    QByteArray parseInput(const QString& input, bool hexMode, bool& valid) const;
    // 按当前校验算法追加校验值。
    void appendChecksum(QByteArray& data) const;
    // 返回结束符字节。
    QByteArray suffixBytes() const;
    // 判断预设内容是否可以作为发送数据。
    static bool isContentValid(int mode, const QString& content);
    // 把 HEX 文本规范为大写两字符一组；出现非 HEX 字符时返回 false。
    static bool formatHexText(const QString& text, QString& formatted);

    ConnectionController* _connection{nullptr}; // 发送通道控制器
    QTimer* _timer{nullptr};                    // 连续发送定时器

    QVariantList _checksumOptions; // 校验算法候选值
    QVariantList _suffixOptions;   // 结束符候选值
    QVariantList _quickItems;      // 多字符串预设

    QString _textInput; // 文本发送内容
    QString _hexInput;  // HEX 发送内容

    int _checksum{0};   // 校验算法
    int _suffix{1};     // 结束符序号，默认 \n
    int _interval{1000}; // 连续发送间隔

    bool _hexMode{false};    // 是否 HEX 发送
    bool _continuous{false}; // 是否正在连续发送
    bool _canSend{false};    // 是否满足发送条件
};

#endif // TRANSMITCONTROLLER_H
