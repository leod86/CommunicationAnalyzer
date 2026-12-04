#ifndef PROTOCOLCONTROLLER_H
#define PROTOCOLCONTROLLER_H

#include <QByteArray>
#include <QColor>
#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <qqmlintegration.h>

class QJSEngine;
class QTimer;
class TrafficController;

/*****************************************************
类名称：ProtocolController
类功能：协议解析配置的后端，维护多套协议配置及其字段，按字段长度与匹配HEX
        连续匹配报文，把命中的字段颜色交给收发记录控制器着色显示
*****************************************************/
class ProtocolController final : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Protocol)
    QML_SINGLETON

    // 全部协议配置的名称，供界面下拉框列出。
    Q_PROPERTY(QStringList configNames READ configNames NOTIFY configNamesChanged FINAL)
    // 当前生效的配置序号，-1 表示不启用，保存在 protocol/activeIndex。
    Q_PROPERTY(int activeIndex READ activeIndex WRITE setActiveIndex NOTIFY activeIndexChanged FINAL)
    // 当前配置的字段列表，元素为 {name, hex, length, lengthEditable, color}。
    Q_PROPERTY(QVariantList fields READ fields NOTIFY fieldsChanged FINAL)

public:
    // 返回 QML 单例使用的唯一实例。
    static ProtocolController* create(QQmlEngine* engine, QJSEngine* scriptEngine);

    // 创建协议配置控制器，绑定收发记录控制器并读取协议配置。
    explicit ProtocolController(TrafficController* traffic, QObject* parent = nullptr);
    // 释放控制器。
    ~ProtocolController() override;

    // 返回全部协议配置的名称。
    QStringList configNames() const;
    // 返回当前生效的配置序号。
    int activeIndex() const;
    // 设置当前生效的配置序号，超出范围或不变时忽略。
    void setActiveIndex(int activeIndex);

    // 返回当前配置的字段列表。
    QVariantList fields() const;

    // 新建一个自动命名的协议配置并切换为当前配置。
    Q_INVOKABLE void addConfig();
    // 删除当前协议配置并回到不启用状态。
    Q_INVOKABLE void removeActiveConfig();
    // 在当前配置末尾新增一个带默认颜色的字段。
    Q_INVOKABLE void addField();
    // 删除当前配置中的指定字段。
    Q_INVOKABLE void removeField(int index);
    // 设置指定字段的名称。
    Q_INVOKABLE void setFieldName(int index, const QString& name);
    // 设置指定字段的匹配HEX，并按字节数同步长度。
    Q_INVOKABLE void setFieldHex(int index, const QString& hex);
    // 设置指定字段的长度，匹配HEX非空时忽略。
    Q_INVOKABLE void setFieldLength(int index, int length);
    // 设置指定字段的标记颜色。
    Q_INVOKABLE void setFieldColor(int index, const QColor& color);

signals:
    // 协议配置名称列表变化信号。
    void configNamesChanged();
    // 当前生效配置变化信号。
    void activeIndexChanged();
    // 字段列表结构变化信号（增删字段、切换配置、改颜色）。
    void fieldsChanged();
    // 指定字段内容变化信号，供该行刷新长度显示与可编辑状态。
    void fieldChanged(int index);

private:
    // 一个协议字段。
    struct ProtocolField
    {
        QString name;      // 字段名称，仅用于识别
        QByteArray pattern; // 匹配HEX，为空表示该字段为任意字节
        int length{0};      // 字段占用字节数，匹配HEX非空时等于其字节数
        QColor color;       // 标记颜色
    };

    // 一套协议配置。
    struct ProtocolConfig
    {
        QString name;                 // 配置名称
        QList<ProtocolField> fields;  // 配置内的字段，按报文中的先后顺序排列
    };

    // 按当前配置重建字段列表缓存。
    void rebuildFields();
    // 保存设置、刷新着色回调并安排重绘。
    void persist();
    // 把当前配置写入收发记录控制器的着色回调与字段颜色。
    void updateByteColorProvider();
    // 120 毫秒防抖后重绘历史报文。
    void scheduleRerender();
    // 返回当前配置，不启用时返回空指针。
    ProtocolConfig* activeConfig();
    // 返回当前配置中的指定字段，越界返回空指针。
    ProtocolField* currentField(int index);
    // 匹配HEX非空时自动统计并锁定长度，为空时允许手工填写任意长度。
    void updateFieldLengthState(ProtocolField& field);
    // 按字段长度与匹配HEX计算每个字节命中的字段序号，未命中为-1。
    QList<int> computeProtocolByteColors(const QByteArray& data) const;
    // 返回当前配置全部字段的颜色列表。
    QList<QColor> activeProtocolFieldColors() const;
    // 读取全部协议配置与当前选择（含旧键兼容）。
    void loadSettings();
    // 保存全部协议配置与当前选择。
    void saveSettings() const;

    TrafficController* _traffic{nullptr}; // 收发记录控制器
    QTimer* _rerenderTimer{nullptr};      // 重绘防抖计时器

    QList<ProtocolConfig> _configs; // 全部协议配置
    QStringList _configNames;       // 配置名称缓存
    QVariantList _fields;           // 当前配置字段缓存

    int _activeIndex{-1};            // 当前生效的配置序号
    int _nextConfigNumber{1};        // 下一个自动命名的配置序号
};

#endif // PROTOCOLCONTROLLER_H
