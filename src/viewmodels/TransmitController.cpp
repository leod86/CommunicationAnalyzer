#include "viewmodels/TransmitController.h"

#include <QCoreApplication>
#include <QJSEngine>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QVariantMap>

#include "viewmodels/ConnectionController.h"

namespace
{
// 多字符串发送预设数量，与旧面板一致。
constexpr int kQuickItemCount = 50;
// 连续发送间隔范围，与旧面板一致。
constexpr int kMinimumInterval = 10;
constexpr int kMaximumInterval = 600000;
// 单例实例，由 main 在创建 QML 引擎前构造。
TransmitController* s_instance = nullptr;

/*****************************************************
函数名称：QVariantMap makeOption(const QString& text, int value)
入口参数：text为候选文字，value为候选值
出口参数：含 text 与 value 的候选条目
函数功能：构造下拉框候选条目，与旧工具栏选项格式一致
*****************************************************/
QVariantMap makeOption(const QString& text, int value)
{
    QVariantMap option;
    option.insert(QStringLiteral("text"), text);
    option.insert(QStringLiteral("value"), value);
    return option;
}

/*****************************************************
函数名称：QByteArray suffixToBytes(int suffix)
入口参数：suffix为结束符序号
出口参数：结束符字节
函数功能：把结束符序号转换为实际发送的字节
*****************************************************/
QByteArray suffixToBytes(int suffix)
{
    switch (suffix)
    {
    case 1:
        return QByteArray("\n");
    case 2:
        return QByteArray("\r\n");
    case 3:
        return QByteArray("\r");
    default:
        return QByteArray();
    }
}

/*****************************************************
函数名称：int suffixIndexOf(const QVariant& stored)
入口参数：stored为本地设置中保存的结束符字节
出口参数：结束符序号
函数功能：把旧版本保存的结束符字节映射为序号，无法识别时按 \n 处理
*****************************************************/
int suffixIndexOf(const QVariant& stored)
{
    const QByteArray bytes = stored.toByteArray();
    if (bytes.isEmpty())
    {
        return 0;
    }
    if (bytes == QByteArray("\r\n"))
    {
        return 2;
    }
    if (bytes == QByteArray("\r"))
    {
        return 3;
    }
    return 1;
}
} // namespace

/*****************************************************
函数名称：TransmitController* TransmitController::create(QQmlEngine*, QJSEngine*)
入口参数：engine为所属 QML 引擎，scriptEngine为脚本引擎
出口参数：QML 单例使用的唯一实例
函数功能：把 main 中提前创建的实例返回给 QML，并声明由 C++ 持有
*****************************************************/
TransmitController* TransmitController::create(QQmlEngine* engine, QJSEngine* scriptEngine)
{
    if (s_instance == nullptr)
    {
        // 兜底：main 未提前创建时构造一个随应用生命周期存活的实例。
        s_instance = new TransmitController(ConnectionController::create(engine, scriptEngine),
                                            QCoreApplication::instance());
    }

    // 实例由 C++ 持有，QML 引擎销毁时不得删除。
    QQmlEngine::setObjectOwnership(s_instance, QQmlEngine::CppOwnership);
    return s_instance;
}

/*****************************************************
函数名称：TransmitController::TransmitController(ConnectionController* connection, QObject* parent)
入口参数：connection为发送通道控制器，parent为父对象
出口参数：无
函数功能：保存连接控制器、创建连续发送定时器并读取发送选项
*****************************************************/
TransmitController::TransmitController(ConnectionController* connection, QObject* parent)
    : QObject(parent)
    , _connection(connection)
{
    s_instance = this;

    _checksumOptions = {makeOption(QStringLiteral("none"), 0),
                        makeOption(QStringLiteral("XOR8"), 1),
                        makeOption(QStringLiteral("SUM8"), 2),
                        makeOption(QStringLiteral("CRC16"), 3)};
    _suffixOptions = {makeOption(QStringLiteral("none"), 0),
                      makeOption(QStringLiteral("\\n"), 1),
                      makeOption(QStringLiteral("\\r\\n"), 2),
                      makeOption(QStringLiteral("\\r"), 3)};

    _quickItems.reserve(kQuickItemCount);
    for (int index = 0; index < kQuickItemCount; ++index)
    {
        QuickItem item;
        QVariantMap entry;
        entry.insert(QStringLiteral("mode"), item.mode);
        entry.insert(QStringLiteral("content"), item.content);
        entry.insert(QStringLiteral("valid"), item.valid);
        _quickItems.append(entry);
    }

    _timer = new QTimer(this);
    connect(_timer, &QTimer::timeout, this, &TransmitController::send);

    // 连接状态变化时刷新可发送标记，断开后停止连续发送。
    if (_connection != nullptr)
    {
        connect(_connection, &ConnectionController::connectedChanged, this, [this]() {
            updateCanSend();
            if (_continuous && !_connection->connected())
            {
                stopContinuous(false);
            }
        });
    }

    loadSettings();
    updateCanSend();
}

/*****************************************************
函数名称：TransmitController::~TransmitController()
入口参数：无
出口参数：无
函数功能：停止连续发送定时器
*****************************************************/
TransmitController::~TransmitController()
{
    if (_timer != nullptr)
    {
        _timer->stop();
    }
}

/*****************************************************
函数名称：void TransmitController::loadSettings()
入口参数：无
出口参数：无
函数功能：从本地设置恢复发送类型、间隔、校验、结束符与全部预设
*****************************************************/
void TransmitController::loadSettings()
{
    QSettings settings;
    _hexMode = settings.value(QStringLiteral("transmit/hexMode"), false).toBool();

    const int storedInterval = settings.value(QStringLiteral("transmit/interval"), 1000).toInt();
    _interval = qBound(kMinimumInterval, storedInterval, kMaximumInterval);

    const int storedChecksum = settings.value(QStringLiteral("transmit/checksum"), 0).toInt();
    if (storedChecksum >= 0 && storedChecksum < _checksumOptions.size())
    {
        _checksum = storedChecksum;
    }

    _suffix = suffixIndexOf(settings.value(QStringLiteral("transmit/suffix"), QByteArray("\n")));

    for (int index = 0; index < _quickItems.size(); ++index)
    {
        const QString keyPrefix = QStringLiteral("quickSend/%1/").arg(index);
        QuickItem item;
        item.mode = settings.value(keyPrefix + QStringLiteral("mode"), 0).toInt() == 1 ? 1 : 0;
        item.content = settings.value(keyPrefix + QStringLiteral("content")).toString();
        item.valid = isContentValid(item.mode, item.content);

        QVariantMap entry;
        entry.insert(QStringLiteral("mode"), item.mode);
        entry.insert(QStringLiteral("content"), item.content);
        entry.insert(QStringLiteral("valid"), item.valid);
        _quickItems[index] = entry;
    }
}

/*****************************************************
函数名称：void TransmitController::saveSettings() const
入口参数：无
出口参数：无
函数功能：把发送类型、间隔、校验与结束符写入本地设置
*****************************************************/
void TransmitController::saveSettings() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("transmit/hexMode"), _hexMode);
    settings.setValue(QStringLiteral("transmit/interval"), _interval);
    settings.setValue(QStringLiteral("transmit/checksum"), _checksum);
    settings.setValue(QStringLiteral("transmit/suffix"), suffixToBytes(_suffix));
    settings.sync();
}

/*****************************************************
函数名称：void TransmitController::saveQuickItem(int index) const
入口参数：index为预设序号
出口参数：无
函数功能：把指定预设的类型与内容写入本地设置
*****************************************************/
void TransmitController::saveQuickItem(int index) const
{
    if (index < 0 || index >= _quickItems.size())
    {
        return;
    }

    const QVariantMap entry = _quickItems.at(index).toMap();
    const QString keyPrefix = QStringLiteral("quickSend/%1/").arg(index);
    QSettings settings;
    settings.setValue(keyPrefix + QStringLiteral("mode"), entry.value(QStringLiteral("mode")));
    settings.setValue(keyPrefix + QStringLiteral("content"), entry.value(QStringLiteral("content")));
    settings.sync();
}

/*****************************************************
函数名称：QString TransmitController::textInput() const
入口参数：无
出口参数：文本发送内容
函数功能：返回当前文本发送内容
*****************************************************/
QString TransmitController::textInput() const
{
    return _textInput;
}

/*****************************************************
函数名称：void TransmitController::setTextInput(const QString& textInput)
入口参数：textInput为文本发送内容
出口参数：无
函数功能：保存文本内容并把 UTF-8 字节实时转换为带空格的 HEX 显示
*****************************************************/
void TransmitController::setTextInput(const QString& textInput)
{
    if (_textInput == textInput)
    {
        return;
    }

    _textInput = textInput;
    emit textInputChanged();

    const QString hexText = QString::fromLatin1(_textInput.toUtf8().toHex(' ').toUpper());
    if (_hexInput != hexText)
    {
        _hexInput = hexText;
        emit hexInputChanged();
    }

    updateCanSend();
}

/*****************************************************
函数名称：QString TransmitController::hexInput() const
入口参数：无
出口参数：HEX 发送内容
函数功能：返回当前 HEX 发送内容
*****************************************************/
QString TransmitController::hexInput() const
{
    return _hexInput;
}

/*****************************************************
函数名称：void TransmitController::setHexInput(const QString& hexInput)
入口参数：hexInput为HEX发送内容
出口参数：无
函数功能：规范 HEX 输入，出现非 HEX 字符时保持原内容，完整合法时同步文本显示
*****************************************************/
void TransmitController::setHexInput(const QString& hexInput)
{
    if (_hexInput == hexInput)
    {
        return;
    }

    QString formatted;
    if (!formatHexText(hexInput, formatted))
    {
        // 非法字符不允许写入，界面保持原有内容。
        return;
    }

    _hexInput = formatted;
    emit hexInputChanged();

    QString normalized = _hexInput;
    normalized.remove(QRegularExpression(QStringLiteral("\\s+")));
    if (normalized.size() % 2 != 0)
    {
        updateCanSend();
        return;
    }

    const QString textValue = QString::fromUtf8(QByteArray::fromHex(normalized.toLatin1()));
    if (_textInput != textValue)
    {
        _textInput = textValue;
        emit textInputChanged();
    }

    updateCanSend();
}

/*****************************************************
函数名称：bool TransmitController::hexMode() const
入口参数：无
出口参数：是否为 HEX 发送
函数功能：返回当前发送类型
*****************************************************/
bool TransmitController::hexMode() const
{
    return _hexMode;
}

/*****************************************************
函数名称：void TransmitController::setHexMode(bool hexMode)
入口参数：hexMode为是否为HEX发送
出口参数：无
函数功能：切换发送类型并保存
*****************************************************/
void TransmitController::setHexMode(bool hexMode)
{
    if (_hexMode == hexMode)
    {
        return;
    }

    _hexMode = hexMode;
    emit hexModeChanged();
    updateCanSend();
    saveSettings();
}

/*****************************************************
函数名称：int TransmitController::checksum() const
入口参数：无
出口参数：校验算法
函数功能：返回当前校验算法
*****************************************************/
int TransmitController::checksum() const
{
    return _checksum;
}

/*****************************************************
函数名称：void TransmitController::setChecksum(int checksum)
入口参数：checksum为校验算法
出口参数：无
函数功能：设置校验算法并保存
*****************************************************/
void TransmitController::setChecksum(int checksum)
{
    if (_checksum == checksum || checksum < 0 || checksum >= _checksumOptions.size())
    {
        return;
    }

    _checksum = checksum;
    emit checksumChanged();
    saveSettings();
}

/*****************************************************
函数名称：QVariantList TransmitController::checksumOptions() const
入口参数：无
出口参数：校验算法候选值
函数功能：返回下拉框使用的校验算法候选值
*****************************************************/
QVariantList TransmitController::checksumOptions() const
{
    return _checksumOptions;
}

/*****************************************************
函数名称：int TransmitController::suffix() const
入口参数：无
出口参数：结束符序号
函数功能：返回当前结束符序号
*****************************************************/
int TransmitController::suffix() const
{
    return _suffix;
}

/*****************************************************
函数名称：void TransmitController::setSuffix(int suffix)
入口参数：suffix为结束符序号
出口参数：无
函数功能：设置结束符并保存
*****************************************************/
void TransmitController::setSuffix(int suffix)
{
    if (_suffix == suffix || suffix < 0 || suffix >= _suffixOptions.size())
    {
        return;
    }

    _suffix = suffix;
    emit suffixChanged();
    saveSettings();
}

/*****************************************************
函数名称：QVariantList TransmitController::suffixOptions() const
入口参数：无
出口参数：结束符候选值
函数功能：返回下拉框使用的结束符候选值
*****************************************************/
QVariantList TransmitController::suffixOptions() const
{
    return _suffixOptions;
}

/*****************************************************
函数名称：int TransmitController::interval() const
入口参数：无
出口参数：连续发送间隔
函数功能：返回当前连续发送间隔
*****************************************************/
int TransmitController::interval() const
{
    return _interval;
}

/*****************************************************
函数名称：void TransmitController::setInterval(int interval)
入口参数：interval为连续发送间隔
出口参数：无
函数功能：保存限定范围内的间隔，运行中立即应用到定时器
*****************************************************/
void TransmitController::setInterval(int interval)
{
    const int bounded = qBound(kMinimumInterval, interval, kMaximumInterval);
    if (_interval == bounded)
    {
        return;
    }

    _interval = bounded;
    emit intervalChanged();
    saveSettings();
    if (_timer->isActive())
    {
        // 运行中修改间隔，立即按新间隔重启定时器。
        _timer->start(_interval);
    }
}

/*****************************************************
函数名称：bool TransmitController::continuous() const
入口参数：无
出口参数：是否正在连续发送
函数功能：返回连续发送状态
*****************************************************/
bool TransmitController::continuous() const
{
    return _continuous;
}

/*****************************************************
函数名称：bool TransmitController::canSend() const
入口参数：无
出口参数：是否满足发送条件
函数功能：返回发送按钮的可用状态
*****************************************************/
bool TransmitController::canSend() const
{
    return _canSend;
}

/*****************************************************
函数名称：QVariantList TransmitController::quickItems() const
入口参数：无
出口参数：多字符串预设
函数功能：返回界面列表使用的 50 条预设
*****************************************************/
QVariantList TransmitController::quickItems() const
{
    return _quickItems;
}

/*****************************************************
函数名称：void TransmitController::updateCanSend()
入口参数：无
出口参数：无
函数功能：按连接状态与当前输入是否合法非空刷新可发送标记
*****************************************************/
void TransmitController::updateCanSend()
{
    bool valid = false;
    const QByteArray data = parseInput(_hexMode ? _hexInput : _textInput, _hexMode, valid);
    const bool canSend = _connection != nullptr && _connection->connected() && valid && !data.isEmpty();
    if (canSend == _canSend)
    {
        return;
    }

    _canSend = canSend;
    emit canSendChanged();
}

/*****************************************************
函数名称：void TransmitController::send()
入口参数：无
出口参数：无
函数功能：校验输入后追加校验与结束符发送一次，输入非法时停止连续发送并提示
*****************************************************/
void TransmitController::send()
{
    bool valid = false;
    QByteArray data = parseInput(_hexMode ? _hexInput : _textInput, _hexMode, valid);
    if (!valid)
    {
        stopContinuous(false);
        emit notify(QStringLiteral("error"), tr("发送"),
                    tr("HEX 数据必须由偶数个十六进制字符组成"));
        return;
    }

    if (data.isEmpty())
    {
        stopContinuous(false);
        emit notify(QStringLiteral("error"), tr("发送"), tr("发送数据不能为空"));
        return;
    }

    if (_connection == nullptr || !_connection->connected())
    {
        stopContinuous(false);
        emit notify(QStringLiteral("warning"), tr("发送"), tr("串口未连接，无法发送"));
        return;
    }

    appendChecksum(data);
    data.append(suffixBytes());
    _connection->send(data);
}

/*****************************************************
函数名称：void TransmitController::setContinuous(bool continuous)
入口参数：continuous为是否启用连续发送
出口参数：无
函数功能：按配置间隔启动或停止连续发送，条件不满足时保持关闭并提示
*****************************************************/
void TransmitController::setContinuous(bool continuous)
{
    if (_continuous == continuous)
    {
        return;
    }

    if (!continuous)
    {
        stopContinuous(true);
        return;
    }

    if (_connection == nullptr || !_connection->connected())
    {
        emit notify(QStringLiteral("error"), tr("连续发送"), tr("串口未连接，无法连续发送"));
        return;
    }

    bool valid = false;
    QByteArray data = parseInput(_hexMode ? _hexInput : _textInput, _hexMode, valid);
    if (!valid || data.isEmpty())
    {
        emit notify(QStringLiteral("error"), tr("连续发送"),
                    valid ? tr("发送数据不能为空") : tr("HEX 数据必须由偶数个十六进制字符组成"));
        return;
    }

    _continuous = true;
    emit continuousChanged();
    _timer->start(_interval);

    // 启动时立即发送一帧，之后按间隔周期发送。
    appendChecksum(data);
    data.append(suffixBytes());
    _connection->send(data);
    emit notify(QStringLiteral("success"), tr("连续发送"),
                tr("已启动，发送间隔 %1 ms").arg(_interval));
}

/*****************************************************
函数名称：void TransmitController::stopContinuous(bool notifyUser)
入口参数：notifyUser为是否提示界面连续发送已停止
出口参数：无
函数功能：停止定时器并复位连续发送状态
*****************************************************/
void TransmitController::stopContinuous(bool notifyUser)
{
    _timer->stop();
    if (!_continuous)
    {
        return;
    }

    _continuous = false;
    emit continuousChanged();
    if (notifyUser)
    {
        emit notify(QStringLiteral("info"), tr("连续发送"), tr("连续发送已停止"));
    }
}

/*****************************************************
函数名称：void TransmitController::setQuickItem(int index, int mode, const QString& content)
入口参数：index为预设序号，mode为发送类型，content为预设内容
出口参数：无
函数功能：更新指定预设并刷新其可发送状态，同时保存到本地设置
*****************************************************/
void TransmitController::setQuickItem(int index, int mode, const QString& content)
{
    if (index < 0 || index >= _quickItems.size())
    {
        return;
    }

    QVariantMap entry;
    const int normalizedMode = mode == 1 ? 1 : 0;
    entry.insert(QStringLiteral("mode"), normalizedMode);
    entry.insert(QStringLiteral("content"), content);
    entry.insert(QStringLiteral("valid"), isContentValid(normalizedMode, content));
    if (_quickItems.at(index) == entry)
    {
        return;
    }

    // 这里不发 quickItemsChanged：列表模型重建会销毁正在编辑的行并丢失焦点，
    // 界面的可发送状态由行内自行校验，模型只在读取时提供内容。
    _quickItems[index] = entry;
    saveQuickItem(index);
}

/*****************************************************
函数名称：QVariantMap TransmitController::quickItem(int index) const
入口参数：index为预设序号
出口参数：预设内容 {mode, content, valid}，越界返回空表
函数功能：返回指定预设的最新内容，列表行重建时据此回填
*****************************************************/
QVariantMap TransmitController::quickItem(int index) const
{
    if (index < 0 || index >= _quickItems.size())
    {
        return QVariantMap();
    }

    return _quickItems.at(index).toMap();
}

/*****************************************************
函数名称：void TransmitController::sendQuick(int index)
入口参数：index为预设序号
出口参数：无
函数功能：解析指定预设并追加校验与结束符后发送
*****************************************************/
void TransmitController::sendQuick(int index)
{
    if (index < 0 || index >= _quickItems.size())
    {
        return;
    }

    const QVariantMap entry = _quickItems.at(index).toMap();
    const bool hexMode = entry.value(QStringLiteral("mode")).toInt() == 1;
    bool valid = false;
    QByteArray data = parseInput(entry.value(QStringLiteral("content")).toString(), hexMode, valid);
    if (!valid)
    {
        emit notify(QStringLiteral("error"), tr("多字符串发送"),
                    tr("预设 %1 的HEX数据格式不正确").arg(index + 1));
        return;
    }

    appendChecksum(data);
    data.append(suffixBytes());
    if (data.isEmpty())
    {
        emit notify(QStringLiteral("error"), tr("多字符串发送"),
                    tr("预设 %1 的发送数据不能为空").arg(index + 1));
        return;
    }

    if (_connection == nullptr || !_connection->connected())
    {
        emit notify(QStringLiteral("warning"), tr("多字符串发送"), tr("串口未连接，无法发送"));
        return;
    }

    _connection->send(data);
}

/*****************************************************
函数名称：QByteArray TransmitController::parseInput(const QString& input, bool hexMode, bool& valid) const
入口参数：input为输入内容，hexMode为HEX解析标记，valid返回输入是否合法
出口参数：解析后的原始字节数据
函数功能：统一解析主发送区与预设区的文本或HEX内容
*****************************************************/
QByteArray TransmitController::parseInput(const QString& input, bool hexMode, bool& valid) const
{
    if (!hexMode)
    {
        valid = true;
        return input.toUtf8();
    }

    QString normalized = input;
    normalized.remove(QRegularExpression(QStringLiteral("\\s+")));
    const QRegularExpression hexPattern(QStringLiteral("^[0-9A-Fa-f]*$"));
    valid = (normalized.size() % 2 == 0) && hexPattern.match(normalized).hasMatch();
    return valid ? QByteArray::fromHex(normalized.toLatin1()) : QByteArray();
}

/*****************************************************
函数名称：void TransmitController::appendChecksum(QByteArray& data) const
入口参数：data为待追加校验的发送数据
出口参数：无
函数功能：计算并追加XOR8、SUM8或Modbus CRC16校验
*****************************************************/
void TransmitController::appendChecksum(QByteArray& data) const
{
    if (_checksum == 0)
    {
        return;
    }

    if (_checksum == 1 || _checksum == 2)
    {
        quint8 checksum = 0;
        for (const char byte : data)
        {
            // 1 为逐字节异或，2 为逐字节累加。
            checksum = _checksum == 1
                ? static_cast<quint8>(checksum ^ static_cast<quint8>(byte))
                : static_cast<quint8>(checksum + static_cast<quint8>(byte));
        }
        data.append(static_cast<char>(checksum));
        return;
    }

    quint16 crc = 0xFFFF;
    for (const char byte : data)
    {
        crc ^= static_cast<quint8>(byte);
        for (int bit = 0; bit < 8; ++bit)
        {
            crc = (crc & 0x0001) ? static_cast<quint16>((crc >> 1) ^ 0xA001)
                                 : static_cast<quint16>(crc >> 1);
        }
    }
    data.append(static_cast<char>(crc & 0xFF));
    data.append(static_cast<char>((crc >> 8) & 0xFF));
}

/*****************************************************
函数名称：QByteArray TransmitController::suffixBytes() const
入口参数：无
出口参数：结束符字节
函数功能：返回当前结束符对应的字节
*****************************************************/
QByteArray TransmitController::suffixBytes() const
{
    return suffixToBytes(_suffix);
}

/*****************************************************
函数名称：bool TransmitController::isContentValid(int mode, const QString& content)
入口参数：mode为发送类型，content为预设内容
出口参数：内容是否可以作为发送数据
函数功能：判断预设内容是否非空且HEX格式完整
*****************************************************/
bool TransmitController::isContentValid(int mode, const QString& content)
{
    if (content.isEmpty())
    {
        return false;
    }

    if (mode != 1)
    {
        return true;
    }

    QString normalized = content;
    normalized.remove(QRegularExpression(QStringLiteral("\\s+")));
    const QRegularExpression hexPattern(QStringLiteral("^[0-9A-Fa-f]*$"));
    return (normalized.size() % 2 == 0) && hexPattern.match(normalized).hasMatch()
        && !normalized.isEmpty();
}

/*****************************************************
函数名称：bool TransmitController::formatHexText(const QString& text, QString& formatted)
入口参数：text为原始输入，formatted返回规范化后的内容
出口参数：输入是否只包含HEX字符
函数功能：把HEX文本规范为大写并每两个字符插入一个空格
*****************************************************/
bool TransmitController::formatHexText(const QString& text, QString& formatted)
{
    QString normalized;
    normalized.reserve(text.size());
    for (const QChar character : text)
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
            return false;
        }

        normalized.append(upperCharacter);
    }

    formatted.clear();
    formatted.reserve(normalized.size() + normalized.size() / 2);
    for (int index = 0; index < normalized.size(); ++index)
    {
        if (index > 0 && index % 2 == 0)
        {
            formatted.append(QLatin1Char(' '));
        }
        formatted.append(normalized.at(index));
    }
    return true;
}
