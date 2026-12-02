#ifndef BLECHARACTERISTICPANEL_H
#define BLECHARACTERISTICPANEL_H

#include <QFrame>
#include <QList>

#include "communication/BleTypes.h"

class ElaToggleButton;
class QScrollArea;
class QVBoxLayout;

class BleCharacteristicPanel final : public QFrame
{
    Q_OBJECT

public:
    // 创建 BLE 特征 Rx/Tx 选择面板。
    explicit BleCharacteristicPanel(QWidget* parent = nullptr);
    // 释放 BLE 特征选择面板。
    ~BleCharacteristicPanel() override;

    // 按最新特征列表刷新面板显示。
    void setCharacteristics(const QList<BleCharacteristicInfo>& characteristics);

signals:
    // 通知用户切换了某个特征的接收状态。
    void rxToggled(const QString& serviceUuid, const QString& uuid, bool enabled);
    // 通知用户选择了发送特征，参数为空表示不发送。
    void txSelected(const QString& serviceUuid, const QString& uuid);

private:
    // 清空并重建服务标题与特征行。
    void rebuildRows();
    // 清空列表布局中的全部控件。
    void clearRows();
    // 应用当前主题的配色。
    void applyTheme();
    // 生成完整 UUID 的显示文本。
    QString fullUuidText(const QString& uuid) const;
    // 生成短 UUID 的显示文本，128 位 UUID 返回完整形式。
    QString shortUuidText(const QString& uuid) const;

    QScrollArea* _scrollArea{nullptr};
    QWidget* _listWidget{nullptr};
    QVBoxLayout* _listLayout{nullptr};
    QList<ElaToggleButton*> _txButtons;
    QList<BleCharacteristicInfo> _characteristics;
};

#endif // BLECHARACTERISTICPANEL_H
