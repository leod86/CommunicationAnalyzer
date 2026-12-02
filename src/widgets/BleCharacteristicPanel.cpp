#include "widgets/BleCharacteristicPanel.h"

#include "ElaTheme.h"
#include "ElaToggleButton.h"

#include <QColor>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QLayout>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace
{
// 蓝牙基础 UUID 后缀，用于识别 16 位短 UUID。
const QString kBluetoothBaseUuidSuffix = QStringLiteral("-0000-1000-8000-00805F9B34FB");
// 特征列表区域的最大高度，超过八行时出现滚动条。
constexpr int kListMaximumHeight = 320;
}

/*****************************************************
函数名称：BleCharacteristicPanel::BleCharacteristicPanel(QWidget* parent)
入口参数：parent为父窗口
出口参数：无
函数功能：创建跟随主题配色的 BLE 特征 Rx/Tx 选择弹出面板
*****************************************************/
BleCharacteristicPanel::BleCharacteristicPanel(QWidget* parent)
    : QFrame(parent, Qt::Popup)
{
    setObjectName(QStringLiteral("BleCharacteristicPanel"));
    setFrameShape(QFrame::NoFrame);
    setFocusPolicy(Qt::NoFocus);
    setMinimumWidth(380);
    setMaximumWidth(480);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(10, 8, 10, 8);
    rootLayout->setSpacing(6);

    _scrollArea = new QScrollArea(this);
    _scrollArea->setWidgetResizable(true);
    _scrollArea->setFrameShape(QFrame::NoFrame);
    _scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    _scrollArea->setMaximumHeight(kListMaximumHeight);

    _listWidget = new QWidget(_scrollArea);
    _listLayout = new QVBoxLayout(_listWidget);
    _listLayout->setContentsMargins(0, 0, 4, 0);
    _listLayout->setSpacing(2);
    _listLayout->addStretch();
    _scrollArea->setWidget(_listWidget);
    rootLayout->addWidget(_scrollArea);

    // 主题切换后重新取色并重建行控件。
    connect(eTheme, &ElaTheme::themeModeChanged, this, [this](ElaThemeType::ThemeMode) {
        applyTheme();
        rebuildRows();
    });
    applyTheme();
}

/*****************************************************
函数名称：BleCharacteristicPanel::~BleCharacteristicPanel()
入口参数：无
出口参数：无
函数功能：释放特征选择面板
*****************************************************/
BleCharacteristicPanel::~BleCharacteristicPanel() = default;

/*****************************************************
函数名称：void BleCharacteristicPanel::applyTheme()
入口参数：无
出口参数：无
函数功能：按当前 Ela 主题配色设置面板背景与边框
*****************************************************/
void BleCharacteristicPanel::applyTheme()
{
    const ElaThemeType::ThemeMode mode = eTheme->getThemeMode();
    const QColor baseColor = eTheme->getThemeColor(mode, ElaThemeType::PopupBase);
    const QColor borderColor = eTheme->getThemeColor(mode, ElaThemeType::PopupBorder);
    setStyleSheet(QStringLiteral("BleCharacteristicPanel { background-color: %1; border: 1px solid %2;"
                                 " border-radius: 8px; }")
                      .arg(baseColor.name(), borderColor.name()));
    _scrollArea->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; border: none; }"));
    _listWidget->setStyleSheet(QStringLiteral("background: transparent;"));
}

/*****************************************************
函数名称：QString BleCharacteristicPanel::fullUuidText(const QString& uuid) const
入口参数：uuid为特征或服务的 UUID 字符串
出口参数：去掉花括号并大写的 UUID 文本
函数功能：生成面板中的完整 UUID 显示文本
*****************************************************/
QString BleCharacteristicPanel::fullUuidText(const QString& uuid) const
{
    QString text = uuid;
    text.remove(QLatin1Char('{'));
    text.remove(QLatin1Char('}'));
    return text.toUpper();
}

/*****************************************************
函数名称：QString BleCharacteristicPanel::shortUuidText(const QString& uuid) const
入口参数：uuid为特征或服务的 UUID 字符串
出口参数：16 位 UUID 返回四位十六进制，其他返回完整 UUID
函数功能：生成面板中的短 UUID 显示文本
*****************************************************/
QString BleCharacteristicPanel::shortUuidText(const QString& uuid) const
{
    const QString text = fullUuidText(uuid);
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

/*****************************************************
函数名称：void BleCharacteristicPanel::setCharacteristics(const QList<BleCharacteristicInfo>& characteristics)
入口参数：characteristics为最新特征信息列表
出口参数：无
函数功能：刷新特征列表并保持原滚动位置
*****************************************************/
void BleCharacteristicPanel::setCharacteristics(const QList<BleCharacteristicInfo>& characteristics)
{
    _characteristics = characteristics;
    const int scrollValue = _scrollArea->verticalScrollBar()->value();
    rebuildRows();
    _scrollArea->verticalScrollBar()->setValue(scrollValue);
}

/*****************************************************
函数名称：void BleCharacteristicPanel::clearRows()
入口参数：无
出口参数：无
函数功能：清空列表布局中的全部行控件
*****************************************************/
void BleCharacteristicPanel::clearRows()
{
    _txButtons.clear();
    while (QLayoutItem* item = _listLayout->takeAt(0))
    {
        if (QWidget* widget = item->widget())
        {
            widget->deleteLater();
        }
        delete item;
    }
}

/*****************************************************
函数名称：void BleCharacteristicPanel::rebuildRows()
入口参数：无
出口参数：无
函数功能：按当前特征列表重建服务标题行与特征行
*****************************************************/
void BleCharacteristicPanel::rebuildRows()
{
    clearRows();

    const ElaThemeType::ThemeMode mode = eTheme->getThemeMode();
    const QColor textColor = eTheme->getThemeColor(mode, ElaThemeType::BasicText);
    const QColor detailColor = eTheme->getThemeColor(mode, ElaThemeType::BasicDetailsText);

    if (_characteristics.isEmpty())
    {
        auto* emptyLabel = new QLabel(QStringLiteral("未发现可用特征"), _listWidget);
        emptyLabel->setStyleSheet(QStringLiteral("color: %1;").arg(detailColor.name()));
        _listLayout->addWidget(emptyLabel);
        _listLayout->addStretch();
        return;
    }

    QString currentServiceUuid;
    for (int index = 0; index < _characteristics.size(); ++index)
    {
        const BleCharacteristicInfo& info = _characteristics.at(index);

        // 服务分组标题：名称 + 完整 UUID。
        if (info.serviceUuid != currentServiceUuid)
        {
            currentServiceUuid = info.serviceUuid;
            auto* titleRow = new QWidget(_listWidget);
            auto* titleLayout = new QHBoxLayout(titleRow);
            titleLayout->setContentsMargins(0, index == 0 ? 0 : 6, 0, 2);
            titleLayout->setSpacing(6);

            const QString serviceName = info.serviceName.isEmpty() ? shortUuidText(info.serviceUuid)
                                                                   : info.serviceName;
            auto* titleLabel = new QLabel(serviceName, titleRow);
            QFont titleFont = titleLabel->font();
            titleFont.setBold(true);
            titleLabel->setFont(titleFont);
            titleLabel->setStyleSheet(QStringLiteral("color: %1;").arg(textColor.name()));

            auto* uuidLabel = new QLabel(fullUuidText(info.serviceUuid), titleRow);
            QFont detailFont = uuidLabel->font();
            if (detailFont.pointSizeF() > 0)
            {
                detailFont.setPointSizeF(detailFont.pointSizeF() * 0.85);
            }
            uuidLabel->setFont(detailFont);
            uuidLabel->setStyleSheet(QStringLiteral("color: %1;").arg(detailColor.name()));

            titleLayout->addWidget(titleLabel);
            titleLayout->addWidget(uuidLabel, 1);
            _listLayout->addWidget(titleRow);
        }

        // 特征行：名称或短 UUID + Rx/Tx 开关。
        auto* rowWidget = new QWidget(_listWidget);
        auto* rowLayout = new QHBoxLayout(rowWidget);
        rowLayout->setContentsMargins(12, 0, 0, 0);
        rowLayout->setSpacing(4);

        const QString characteristicName = info.name.isEmpty() ? shortUuidText(info.uuid) : info.name;
        auto* nameLabel = new QLabel(characteristicName, rowWidget);
        nameLabel->setStyleSheet(QStringLiteral("color: %1;").arg(textColor.name()));
        nameLabel->setToolTip(fullUuidText(info.uuid));

        auto* rxButton = new ElaToggleButton(QStringLiteral("Rx"), rowWidget);
        rxButton->setFixedSize(42, 24);
        rxButton->setEnabled(info.canNotify);
        rxButton->setIsToggled(info.rxEnabled);
        rxButton->setToolTip(info.canNotify ? QStringLiteral("使能该特征接收数据")
                                            : QStringLiteral("该特征不支持通知"));

        auto* txButton = new ElaToggleButton(QStringLiteral("Tx"), rowWidget);
        txButton->setFixedSize(42, 24);
        txButton->setEnabled(info.canWrite);
        txButton->setIsToggled(info.txSelected);
        txButton->setToolTip(info.canWrite ? QStringLiteral("使用该特征发送数据")
                                           : QStringLiteral("该特征不支持写入"));

        const QString serviceUuid = info.serviceUuid;
        const QString characteristicUuid = info.uuid;
        connect(rxButton, &ElaToggleButton::toggled, this,
                [this, serviceUuid, characteristicUuid](bool checked) {
            emit rxToggled(serviceUuid, characteristicUuid, checked);
        });
        connect(txButton, &ElaToggleButton::toggled, this,
                [this, serviceUuid, characteristicUuid, txButton](bool checked) {
            if (!checked)
            {
                emit txSelected(QString(), QString());
                return;
            }

            // Tx 单选：取消其他特征的选中状态。
            for (ElaToggleButton* button : _txButtons)
            {
                if (button == txButton)
                {
                    continue;
                }
                const QSignalBlocker blocker(button);
                button->setIsToggled(false);
            }
            emit txSelected(serviceUuid, characteristicUuid);
        });
        _txButtons.append(txButton);

        rowLayout->addWidget(nameLabel, 1);
        rowLayout->addWidget(rxButton);
        rowLayout->addWidget(txButton);
        _listLayout->addWidget(rowWidget);
    }

    _listLayout->addStretch();
}
