#include "viewmodels/ProtocolController.h"

#include <QCoreApplication>
#include <QJSEngine>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QVariantMap>

#include <functional>

#include "viewmodels/TrafficController.h"

namespace
{
// 每个协议配置允许的最大字段数，与旧面板一致。
constexpr int kMaxFieldCount = 16;
// 重绘防抖间隔（毫秒）。
constexpr int kRerenderDelay = 120;
// 单例实例，由 main 在创建 QML 引擎前构造。
ProtocolController* s_instance = nullptr;

/*****************************************************
函数名称：const QList<QColor>& defaultColors()
入口参数：无
出口参数：新建字段时轮换使用的默认标记颜色
函数功能：提供与旧版协议解析面板一致的默认字段颜色
*****************************************************/
const QList<QColor>& defaultColors()
{
    static const QList<QColor> colors = {
        QColor(QStringLiteral("#E53935")),
        QColor(QStringLiteral("#FB8C00")),
        QColor(QStringLiteral("#FDD835")),
        QColor(QStringLiteral("#43A047")),
        QColor(QStringLiteral("#00897B")),
        QColor(QStringLiteral("#1E88E5")),
        QColor(QStringLiteral("#8E24AA")),
        QColor(QStringLiteral("#D81B60"))};
    return colors;
}

/*****************************************************
函数名称：QByteArray parseHexPattern(const QString& hex, bool& valid)
入口参数：hex为界面输入的匹配HEX，valid返回输入是否只包含十六进制字符
出口参数：解析后的匹配字节，奇数个字符时丢弃最后一个
函数功能：把匹配HEX文本规范为大写并转换为字节，与旧面板的解析规则一致
*****************************************************/
QByteArray parseHexPattern(const QString& hex, bool& valid)
{
    QString normalized;
    normalized.reserve(hex.size());
    for (const QChar character : hex)
    {
        if (character.isSpace())
        {
            continue;
        }

        const QChar upperCharacter = character.toUpper();
        const bool isHexCharacter = (upperCharacter >= QLatin1Char('0')
                                     && upperCharacter <= QLatin1Char('9'))
            || (upperCharacter >= QLatin1Char('A') && upperCharacter <= QLatin1Char('F'));
        if (!isHexCharacter)
        {
            valid = false;
            return QByteArray();
        }

        normalized.append(upperCharacter);
    }

    valid = true;
    if (normalized.size() % 2 != 0)
    {
        normalized.chop(1);
    }
    return QByteArray::fromHex(normalized.toLatin1());
}
} // namespace

/*****************************************************
函数名称：ProtocolController* ProtocolController::create(QQmlEngine*, QJSEngine*)
入口参数：engine为所属 QML 引擎，scriptEngine为脚本引擎
出口参数：QML 单例使用的唯一实例
函数功能：把 main 中提前创建的实例返回给 QML，并声明由 C++ 持有
*****************************************************/
ProtocolController* ProtocolController::create(QQmlEngine* engine, QJSEngine* scriptEngine)
{
    if (s_instance == nullptr)
    {
        // 兜底：main 未提前创建时构造一个随应用生命周期存活的实例。
        s_instance = new ProtocolController(TrafficController::create(engine, scriptEngine),
                                            QCoreApplication::instance());
    }

    // 实例由 C++ 持有，QML 引擎销毁时不得删除。
    QQmlEngine::setObjectOwnership(s_instance, QQmlEngine::CppOwnership);
    return s_instance;
}

/*****************************************************
函数名称：ProtocolController::ProtocolController(TrafficController* traffic, QObject* parent)
入口参数：traffic为收发记录控制器，parent为父对象
出口参数：无
函数功能：保存收发记录控制器、创建重绘防抖计时器并读取协议配置
*****************************************************/
ProtocolController::ProtocolController(TrafficController* traffic, QObject* parent)
    : QObject(parent)
    , _traffic(traffic)
{
    s_instance = this;

    _rerenderTimer = new QTimer(this);
    _rerenderTimer->setSingleShot(true);
    _rerenderTimer->setInterval(kRerenderDelay);
    connect(_rerenderTimer, &QTimer::timeout, this, [this]() {
        if (_traffic != nullptr)
        {
            _traffic->rerender();
        }
    });

    loadSettings();
    rebuildFields();
    updateByteColorProvider();
}

/*****************************************************
函数名称：ProtocolController::~ProtocolController()
入口参数：无
出口参数：无
函数功能：停止重绘防抖计时器
*****************************************************/
ProtocolController::~ProtocolController()
{
    if (_rerenderTimer != nullptr)
    {
        _rerenderTimer->stop();
    }
}

/*****************************************************
函数名称：QStringList ProtocolController::configNames() const
入口参数：无
出口参数：全部协议配置的名称
函数功能：返回下拉框使用的配置名称列表
*****************************************************/
QStringList ProtocolController::configNames() const
{
    return _configNames;
}

/*****************************************************
函数名称：int ProtocolController::activeIndex() const
入口参数：无
出口参数：当前生效的配置序号
函数功能：返回当前生效的配置序号
*****************************************************/
int ProtocolController::activeIndex() const
{
    return _activeIndex;
}

/*****************************************************
函数名称：void ProtocolController::setActiveIndex(int activeIndex)
入口参数：activeIndex为要启用的配置序号，-1表示不启用
出口参数：无
函数功能：切换当前配置，刷新字段列表、着色回调与历史报文
*****************************************************/
void ProtocolController::setActiveIndex(int activeIndex)
{
    if (activeIndex < -1 || activeIndex >= _configs.size() || activeIndex == _activeIndex)
    {
        return;
    }

    _activeIndex = activeIndex;
    rebuildFields();
    emit activeIndexChanged();
    emit fieldsChanged();
    persist();
}

/*****************************************************
函数名称：QVariantList ProtocolController::fields() const
入口参数：无
出口参数：当前配置的字段列表
函数功能：返回界面字段列表使用的数据
*****************************************************/
QVariantList ProtocolController::fields() const
{
    return _fields;
}

/*****************************************************
函数名称：void ProtocolController::rebuildFields()
入口参数：无
出口参数：无
函数功能：按当前配置重建字段列表缓存，供界面列表渲染
*****************************************************/
void ProtocolController::rebuildFields()
{
    QVariantList fields;
    const ProtocolConfig* config = (_activeIndex >= 0 && _activeIndex < _configs.size())
        ? &_configs.at(_activeIndex)
        : nullptr;
    if (config != nullptr)
    {
        fields.reserve(config->fields.size());
        for (const ProtocolField& field : config->fields)
        {
            QVariantMap entry;
            entry.insert(QStringLiteral("name"), field.name);
            entry.insert(QStringLiteral("hex"),
                         QString::fromLatin1(field.pattern.toHex(' ').toUpper()));
            entry.insert(QStringLiteral("length"), field.length);
            entry.insert(QStringLiteral("lengthEditable"), field.pattern.isEmpty());
            entry.insert(QStringLiteral("color"), field.color);
            fields.append(entry);
        }
    }
    _fields = fields;
}

/*****************************************************
函数名称：void ProtocolController::addConfig()
入口参数：无
出口参数：无
函数功能：新建一个自动命名的协议配置并切换为当前配置
*****************************************************/
void ProtocolController::addConfig()
{
    ProtocolConfig config;
    config.name = QStringLiteral("配置%1").arg(_nextConfigNumber);
    ++_nextConfigNumber;
    _configs.append(config);
    _activeIndex = _configs.size() - 1;

    _configNames.clear();
    for (const ProtocolConfig& item : _configs)
    {
        _configNames.append(item.name);
    }

    rebuildFields();
    emit configNamesChanged();
    emit activeIndexChanged();
    emit fieldsChanged();
    persist();
}

/*****************************************************
函数名称：void ProtocolController::removeActiveConfig()
入口参数：无
出口参数：无
函数功能：删除当前协议配置并回到不启用状态
*****************************************************/
void ProtocolController::removeActiveConfig()
{
    if (_activeIndex < 0 || _activeIndex >= _configs.size())
    {
        return;
    }

    _configs.removeAt(_activeIndex);
    _activeIndex = -1;

    _configNames.clear();
    for (const ProtocolConfig& config : _configs)
    {
        _configNames.append(config.name);
    }

    rebuildFields();
    emit configNamesChanged();
    emit activeIndexChanged();
    emit fieldsChanged();
    persist();
}

/*****************************************************
函数名称：void ProtocolController::addField()
入口参数：无
出口参数：无
函数功能：在当前配置末尾新增一个带默认颜色的字段，达到上限或不启用时忽略
*****************************************************/
void ProtocolController::addField()
{
    ProtocolConfig* config = activeConfig();
    if (config == nullptr || config->fields.size() >= kMaxFieldCount)
    {
        return;
    }

    ProtocolField field;
    field.color = defaultColors().at(config->fields.size() % defaultColors().size());
    config->fields.append(field);

    rebuildFields();
    emit fieldsChanged();
    persist();
}

/*****************************************************
函数名称：void ProtocolController::removeField(int index)
入口参数：index为要删除的字段序号
出口参数：无
函数功能：删除当前配置中的指定字段并刷新列表
*****************************************************/
void ProtocolController::removeField(int index)
{
    ProtocolField* field = currentField(index);
    if (field == nullptr)
    {
        return;
    }

    activeConfig()->fields.removeAt(index);
    rebuildFields();
    emit fieldsChanged();
    persist();
}

/*****************************************************
函数名称：void ProtocolController::setFieldName(int index, const QString& name)
入口参数：index为字段序号，name为字段名称
出口参数：无
函数功能：更新字段名称，不刷新字段列表以免打断正在编辑的输入框
*****************************************************/
void ProtocolController::setFieldName(int index, const QString& name)
{
    ProtocolField* field = currentField(index);
    if (field == nullptr || field->name == name)
    {
        return;
    }

    field->name = name;
    persist();
}

/*****************************************************
函数名称：void ProtocolController::setFieldHex(int index, const QString& hex)
入口参数：index为字段序号，hex为界面输入的匹配HEX
出口参数：无
函数功能：解析匹配HEX并同步字段长度，内容变化时通知该行刷新长度显示
*****************************************************/
void ProtocolController::setFieldHex(int index, const QString& hex)
{
    ProtocolField* field = currentField(index);
    if (field == nullptr)
    {
        return;
    }

    bool valid = false;
    const QByteArray pattern = parseHexPattern(hex, valid);
    if (!valid || field->pattern == pattern)
    {
        return;
    }

    field->pattern = pattern;
    updateFieldLengthState(*field);

    // 只通知该行刷新：字段列表整体重建会让正在输入的输入框失去焦点。
    emit fieldChanged(index);
    persist();
}

/*****************************************************
函数名称：void ProtocolController::setFieldLength(int index, int length)
入口参数：index为字段序号，length为字段占用字节数
出口参数：无
函数功能：保存手工填写的字段长度，匹配HEX非空时忽略
*****************************************************/
void ProtocolController::setFieldLength(int index, int length)
{
    ProtocolField* field = currentField(index);
    if (field == nullptr || !field->pattern.isEmpty())
    {
        return;
    }

    const int bounded = length > 0 ? length : 0;
    if (field->length == bounded)
    {
        return;
    }

    field->length = bounded;
    persist();
}

/*****************************************************
函数名称：void ProtocolController::setFieldColor(int index, const QColor& color)
入口参数：index为字段序号，color为标记颜色
出口参数：无
函数功能：更新字段标记颜色并刷新列表与历史报文
*****************************************************/
void ProtocolController::setFieldColor(int index, const QColor& color)
{
    ProtocolField* field = currentField(index);
    if (field == nullptr || !color.isValid() || field->color == color)
    {
        return;
    }

    field->color = color;
    rebuildFields();
    emit fieldsChanged();
    persist();
}

/*****************************************************
函数名称：void ProtocolController::persist()
入口参数：无
出口参数：无
函数功能：保存设置、刷新协议着色回调并安排120毫秒后重绘历史报文
*****************************************************/
void ProtocolController::persist()
{
    saveSettings();
    updateByteColorProvider();
    scheduleRerender();
}

/*****************************************************
函数名称：void ProtocolController::updateByteColorProvider()
入口参数：无
出口参数：无
函数功能：把当前配置的匹配算法与字段颜色交给收发记录控制器，不启用时清空
*****************************************************/
void ProtocolController::updateByteColorProvider()
{
    if (_traffic == nullptr)
    {
        return;
    }

    if (activeConfig() == nullptr)
    {
        _traffic->setByteColorProvider(std::function<QList<int>(const QByteArray&)>(), QList<QColor>());
        return;
    }

    _traffic->setByteColorProvider(
        [this](const QByteArray& data) { return computeProtocolByteColors(data); },
        activeProtocolFieldColors());
}

/*****************************************************
函数名称：void ProtocolController::scheduleRerender()
入口参数：无
出口参数：无
函数功能：合并连续编辑，延迟重绘历史报文
*****************************************************/
void ProtocolController::scheduleRerender()
{
    if (_rerenderTimer == nullptr)
    {
        return;
    }

    _rerenderTimer->start();
}

/*****************************************************
函数名称：ProtocolController::ProtocolConfig* ProtocolController::activeConfig()
入口参数：无
出口参数：当前配置的指针，不启用时返回空
函数功能：按当前生效序号定位配置
*****************************************************/
ProtocolController::ProtocolConfig* ProtocolController::activeConfig()
{
    if (_activeIndex < 0 || _activeIndex >= _configs.size())
    {
        return nullptr;
    }

    return &_configs[_activeIndex];
}

/*****************************************************
函数名称：ProtocolController::ProtocolField* ProtocolController::currentField(int index)
入口参数：index为字段序号
出口参数：当前配置中对应字段的指针，越界返回空
函数功能：按序号定位当前配置中的字段，供编辑方法安全访问
*****************************************************/
ProtocolController::ProtocolField* ProtocolController::currentField(int index)
{
    ProtocolConfig* config = activeConfig();
    if (config == nullptr || index < 0 || index >= config->fields.size())
    {
        return nullptr;
    }

    return &config->fields[index];
}

/*****************************************************
函数名称：void ProtocolController::updateFieldLengthState(ProtocolField& field)
入口参数：field为需要同步的字段
出口参数：无
函数功能：匹配HEX非空时自动统计并锁定长度，为空时允许手工填写任意长度
*****************************************************/
void ProtocolController::updateFieldLengthState(ProtocolField& field)
{
    if (!field.pattern.isEmpty())
    {
        field.length = field.pattern.size();
    }
}

/*****************************************************
函数名称：QList<int> ProtocolController::computeProtocolByteColors(const QByteArray& data) const
入口参数：data为一帧原始字节数据
出口参数：每个字节命中的字段序号列表，未命中为-1
函数功能：按字段长度连续排列成一段特征，匹配HEX须出现在字段起始字节，整段命中后给出标记序号
*****************************************************/
QList<int> ProtocolController::computeProtocolByteColors(const QByteArray& data) const
{
    QList<int> byteColors(data.size(), -1);
    if (data.isEmpty() || _activeIndex < 0 || _activeIndex >= _configs.size())
    {
        return byteColors;
    }

    const QList<ProtocolField>& fields = _configs.at(_activeIndex).fields;

    // 连续帧布局：每个字段按“长度”占用固定字节，匹配HEX从该字段起始字节开始比对，
    // 匹配HEX为空表示该字段为任意字节，未填写长度与匹配HEX的行不参与布局。
    struct LayoutField
    {
        int offset{0};      // 字段在特征中的起始字节
        int length{0};      // 字段占用字节数
        QByteArray pattern; // 匹配HEX
        int fieldIndex{0};  // 字段在配置中的序号
    };

    QList<LayoutField> layout;
    int frameLength = 0;
    bool hasPattern = false;
    for (int fieldIndex = 0; fieldIndex < fields.size(); ++fieldIndex)
    {
        const ProtocolField& field = fields.at(fieldIndex);
        // 匹配HEX决定字段长度；匹配HEX为空时使用手工填写的任意长度。
        const int fieldLength = field.pattern.isEmpty() ? field.length : field.pattern.size();
        if (fieldLength <= 0)
        {
            continue;
        }

        LayoutField layoutField;
        layoutField.offset = frameLength;
        layoutField.length = fieldLength;
        layoutField.pattern = field.pattern;
        layoutField.fieldIndex = fieldIndex;
        layout.append(layoutField);
        frameLength += fieldLength;
        hasPattern = hasPattern || !field.pattern.isEmpty();
    }

    // 没有任何匹配HEX时视为未配置，避免仅凭长度就标记整帧。
    if (!hasPattern || frameLength <= 0 || frameLength > data.size())
    {
        return byteColors;
    }

    // 严格按“长度+HEX”连续匹配整段特征，命中处按各字段占用字节着色。
    for (int start = 0; start + frameLength <= data.size();)
    {
        bool matched = true;
        for (const LayoutField& layoutField : layout)
        {
            if (layoutField.pattern.isEmpty())
            {
                continue;
            }

            const int patternStart = start + layoutField.offset;
            if (patternStart + layoutField.pattern.size() > data.size()
                || data.mid(patternStart, layoutField.pattern.size()) != layoutField.pattern)
            {
                matched = false;
                break;
            }
        }

        if (!matched)
        {
            ++start;
            continue;
        }

        for (const LayoutField& layoutField : layout)
        {
            for (int byteIndex = start + layoutField.offset;
                 byteIndex < start + layoutField.offset + layoutField.length;
                 ++byteIndex)
            {
                if (byteColors.at(byteIndex) < 0)
                {
                    byteColors[byteIndex] = layoutField.fieldIndex;
                }
            }
        }
        start += frameLength;
    }

    return byteColors;
}

/*****************************************************
函数名称：QList<QColor> ProtocolController::activeProtocolFieldColors() const
入口参数：无
出口参数：当前配置全部字段的颜色列表
函数功能：向HEX着色提供与字段序号对应的标记颜色
*****************************************************/
QList<QColor> ProtocolController::activeProtocolFieldColors() const
{
    QList<QColor> colors;
    if (_activeIndex < 0 || _activeIndex >= _configs.size())
    {
        return colors;
    }

    const QList<ProtocolField>& fields = _configs.at(_activeIndex).fields;
    colors.reserve(fields.size());
    for (const ProtocolField& field : fields)
    {
        colors.append(field.color);
    }
    return colors;
}

/*****************************************************
函数名称：void ProtocolController::loadSettings()
入口参数：无
出口参数：无
函数功能：从本地设置恢复全部协议配置、字段和当前选择
*****************************************************/
void ProtocolController::loadSettings()
{
    _configs.clear();

    QSettings settings;
    const QString configsJson = settings.value(QStringLiteral("protocol/configs")).toString();
    if (!configsJson.isEmpty())
    {
        const QJsonDocument document = QJsonDocument::fromJson(configsJson.toUtf8());
        if (document.isArray())
        {
            const QJsonArray configsArray = document.array();
            for (const QJsonValue& configValue : configsArray)
            {
                const QJsonObject configObject = configValue.toObject();
                ProtocolConfig config;
                config.name = configObject.value(QStringLiteral("name")).toString();

                const QJsonArray fieldsArray = configObject.value(QStringLiteral("fields")).toArray();
                for (int fieldIndex = 0; fieldIndex < fieldsArray.size(); ++fieldIndex)
                {
                    const QJsonObject fieldObject = fieldsArray.at(fieldIndex).toObject();
                    ProtocolField field;
                    field.name = fieldObject.value(QStringLiteral("name")).toString();

                    QString hexText = fieldObject.value(QStringLiteral("hex")).toString();
                    hexText.remove(QRegularExpression(QStringLiteral("\\s+")));
                    if (hexText.size() % 2 != 0)
                    {
                        hexText.chop(1);
                    }
                    field.pattern = QByteArray::fromHex(hexText.toLatin1());
                    field.length = fieldObject.value(QStringLiteral("length")).toInt();

                    const QColor color(fieldObject.value(QStringLiteral("color")).toString());
                    field.color = color.isValid()
                        ? color
                        : defaultColors().at(config.fields.size() % defaultColors().size());
                    config.fields.append(field);
                }
                _configs.append(config);
            }
        }
    }

    if (_configs.isEmpty())
    {
        ProtocolConfig config;
        config.name = QStringLiteral("配置1");
        _configs.append(config);
    }

    _configNames.clear();
    for (const ProtocolConfig& config : _configs)
    {
        _configNames.append(config.name);
    }

    int maxNumber = 0;
    static const QRegularExpression namePattern(QStringLiteral("^配置(\\d+)$"));
    for (const ProtocolConfig& config : _configs)
    {
        const QRegularExpressionMatch match = namePattern.match(config.name);
        if (match.hasMatch())
        {
            maxNumber = qMax(maxNumber, match.captured(1).toInt());
        }
    }
    _nextConfigNumber = maxNumber + 1;

    const int activeIndex = settings.value(QStringLiteral("protocol/activeIndex"), -1).toInt();
    _activeIndex = (activeIndex >= 0 && activeIndex < _configs.size()) ? activeIndex : -1;
}

/*****************************************************
函数名称：void ProtocolController::saveSettings() const
入口参数：无
出口参数：无
函数功能：把全部协议配置、字段与当前选择序列化到本地设置
*****************************************************/
void ProtocolController::saveSettings() const
{
    QJsonArray configsArray;
    for (const ProtocolConfig& config : _configs)
    {
        QJsonObject configObject;
        configObject.insert(QStringLiteral("name"), config.name);

        QJsonArray fieldsArray;
        for (const ProtocolField& field : config.fields)
        {
            QJsonObject fieldObject;
            fieldObject.insert(QStringLiteral("name"), field.name);
            fieldObject.insert(QStringLiteral("hex"),
                               QString::fromLatin1(field.pattern.toHex(' ').toUpper()));
            fieldObject.insert(QStringLiteral("length"), field.length);
            fieldObject.insert(QStringLiteral("color"), field.color.name(QColor::HexRgb));
            fieldsArray.append(fieldObject);
        }
        configObject.insert(QStringLiteral("fields"), fieldsArray);
        configsArray.append(configObject);
    }

    QSettings settings;
    settings.setValue(QStringLiteral("protocol/configs"),
                      QString::fromUtf8(QJsonDocument(configsArray).toJson(QJsonDocument::Compact)));
    settings.setValue(QStringLiteral("protocol/activeIndex"), _activeIndex);
    settings.sync();
}
