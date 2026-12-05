#ifndef BLETYPES_H
#define BLETYPES_H

#include <QMetaType>
#include <QString>

// BLE 特征信息，供界面选择接收与发送特征使用。
struct BleCharacteristicInfo
{
    QString serviceUuid;       // 所属服务的 UUID 字符串
    QString serviceName;       // 服务名称，空时由界面显示短 UUID
    QString uuid;              // 特征的 UUID 字符串
    QString name;              // 特征名称，空时由界面显示短 UUID
    bool canNotify{false};     // 是否支持通知或指示
    bool canWrite{false};      // 是否支持写入
    bool rxEnabled{false};     // 是否已使能接收通知
    bool txSelected{false};    // 是否为当前发送特征
};

Q_DECLARE_METATYPE(BleCharacteristicInfo)

#endif // BLETYPES_H
