#include "viewmodels/RtcmController.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QHash>
#include <QJSEngine>
#include <QPair>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <algorithm>

#include "viewmodels/ConnectionController.h"

namespace
{
// 帧流水最多保留的帧数。
constexpr int kMaximumFrameRows = 5000;
// 帧批量插入的刷新间隔。
constexpr int kFlushIntervalMilliseconds = 100;
// 原始数据每行显示的字节数。
constexpr int kRawBytesPerLine = 16;
// 单例实例，由 main 在创建 QML 引擎前构造。
RtcmController* s_instance = nullptr;

/*****************************************************
函数名称：QString syncText(int syncFlag)
入口参数：syncFlag为同步标志，-1表示该消息无此字段
出口参数：同步标志显示文本
函数功能：将同步标志转换为列表显示文本
*****************************************************/
QString syncText(int syncFlag)
{
    return syncFlag < 0 ? QStringLiteral("—") : QString::number(syncFlag);
}

/*****************************************************
函数名称：QVariantMap makeSummaryItem(const QString& title, const QString& value)
入口参数：title为卡片标题，value为卡片数值文本
出口参数：含 title 与 value 的卡片条目
函数功能：构造顶部统计卡片的数据条目
*****************************************************/
QVariantMap makeSummaryItem(const QString& title, const QString& value)
{
    QVariantMap item;
    item.insert(QStringLiteral("title"), title);
    item.insert(QStringLiteral("value"), value);
    return item;
}
} // namespace

// 帧流水模型：保存已解析帧的显示数据与完整解析结果。
class RtcmFrameModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    // 帧流水角色。
    enum Role
    {
        SequenceRole = Qt::UserRole + 1, // 帧序号
        TimeRole,                        // 到达时间
        MessageRole,                     // 消息号
        NameRole,                        // 消息名称
        LengthRole,                      // 载荷长度
        CrcOkRole,                       // CRC 校验是否通过
        SyncRole,                        // 同步标志文本
        SummaryRole                      // 摘要
    };

    // 帧流水的一行。
    struct Row
    {
        quint64 sequence{0};  // 帧序号
        QString time;         // 到达时间文本
        int message{0};       // 消息号
        QString name;         // 消息名称
        int length{0};        // 载荷长度
        bool crcOk{false};    // CRC 校验是否通过
        QString sync;         // 同步标志文本
        QString summary;      // 摘要
        Rtcm3Frame frame;     // 完整解析结果
    };

    // 创建帧流水模型。
    explicit RtcmFrameModel(QObject* parent = nullptr)
        : QAbstractListModel(parent)
    {
    }

    // 返回行数，列表模型不提供子层级。
    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(_rows.size());
    }

    // 返回指定行的角色数据。
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= _rows.size())
        {
            return QVariant();
        }

        const Row& row = _rows.at(index.row());
        switch (role)
        {
        case SequenceRole:
            return QVariant::fromValue(row.sequence);
        case TimeRole:
            return row.time;
        case MessageRole:
            return row.message;
        case NameRole:
            return row.name;
        case LengthRole:
            return row.length;
        case CrcOkRole:
            return row.crcOk;
        case SyncRole:
            return row.sync;
        case SummaryRole:
            return row.summary;
        default:
            return QVariant();
        }
    }

    // 返回角色名称表。
    QHash<int, QByteArray> roleNames() const override
    {
        return {{SequenceRole, QByteArrayLiteral("sequence")},
                {TimeRole, QByteArrayLiteral("time")},
                {MessageRole, QByteArrayLiteral("message")},
                {NameRole, QByteArrayLiteral("name")},
                {LengthRole, QByteArrayLiteral("length")},
                {CrcOkRole, QByteArrayLiteral("crcOk")},
                {SyncRole, QByteArrayLiteral("sync")},
                {SummaryRole, QByteArrayLiteral("summary")}};
    }

    // 在尾部追加一批行。
    void appendRows(const QList<Row>& rows)
    {
        if (rows.isEmpty())
        {
            return;
        }

        const int first = static_cast<int>(_rows.size());
        beginInsertRows(QModelIndex(), first, first + static_cast<int>(rows.size()) - 1);
        _rows.append(rows);
        endInsertRows();
    }

    // 从头部删除指定数量的行。
    void removeFront(int count)
    {
        if (count <= 0 || count > _rows.size())
        {
            return;
        }

        beginRemoveRows(QModelIndex(), 0, count - 1);
        _rows.erase(_rows.begin(), _rows.begin() + count);
        endRemoveRows();
    }

    // 清空全部行。
    void clearRows()
    {
        if (_rows.isEmpty())
        {
            return;
        }

        beginResetModel();
        _rows.clear();
        endResetModel();
    }

    // 返回指定行的数据，越界返回 nullptr。
    const Row* rowAt(int row) const
    {
        return row >= 0 && row < _rows.size() ? &_rows.at(row) : nullptr;
    }

    // 返回指定行的显示文本列表，用于复制。
    QStringList rowTexts(int row) const
    {
        const Row* entry = rowAt(row);
        if (entry == nullptr)
        {
            return QStringList();
        }

        return {QString::number(entry->sequence), entry->time, QString::number(entry->message),
                entry->name, QString::number(entry->length),
                entry->crcOk ? QStringLiteral("通过") : QStringLiteral("错误"), entry->sync,
                entry->summary};
    }

private:
    QList<Row> _rows; // 已展示帧
};

// 消息概览模型：按消息号升序保存每个消息号的累计统计。
class RtcmMessageModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    // 消息概览角色。
    enum Role
    {
        MessageRole = Qt::UserRole + 1, // 消息号
        NameRole,                       // 消息名称
        CountRole,                      // 累计次数
        RatioRole,                      // 占总帧数比例（百分数）
        FrequencyRole,                  // 频率文本
        LastTimeRole,                   // 最后到达时间
        CrcErrorsRole,                  // CRC 错误次数
        SyncRole,                       // 最新帧同步标志文本
        SummaryRole                     // 最新摘要
    };

    // 消息概览的一行。
    struct Row
    {
        int message{0};        // 消息号
        QString name;          // 消息名称
        quint64 count{0};      // 累计次数
        double ratio{0.0};     // 占总帧数比例（百分数）
        QString frequency;     // 频率文本
        QString lastTime;      // 最后到达时间
        quint64 crcErrors{0};  // CRC 错误次数
        QString sync;          // 最新帧同步标志文本
        QString summary;       // 最新摘要
    };

    // 创建消息概览模型。
    explicit RtcmMessageModel(QObject* parent = nullptr)
        : QAbstractListModel(parent)
    {
    }

    // 返回行数，列表模型不提供子层级。
    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(_rows.size());
    }

    // 返回指定行的角色数据。
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= _rows.size())
        {
            return QVariant();
        }

        const Row& row = _rows.at(index.row());
        switch (role)
        {
        case MessageRole:
            return row.message;
        case NameRole:
            return row.name;
        case CountRole:
            return QVariant::fromValue(row.count);
        case RatioRole:
            return row.ratio;
        case FrequencyRole:
            return row.frequency;
        case LastTimeRole:
            return row.lastTime;
        case CrcErrorsRole:
            return QVariant::fromValue(row.crcErrors);
        case SyncRole:
            return row.sync;
        case SummaryRole:
            return row.summary;
        default:
            return QVariant();
        }
    }

    // 返回角色名称表。
    QHash<int, QByteArray> roleNames() const override
    {
        return {{MessageRole, QByteArrayLiteral("message")},
                {NameRole, QByteArrayLiteral("name")},
                {CountRole, QByteArrayLiteral("count")},
                {RatioRole, QByteArrayLiteral("ratio")},
                {FrequencyRole, QByteArrayLiteral("frequency")},
                {LastTimeRole, QByteArrayLiteral("lastTime")},
                {CrcErrorsRole, QByteArrayLiteral("crcErrors")},
                {SyncRole, QByteArrayLiteral("sync")},
                {SummaryRole, QByteArrayLiteral("summary")}};
    }

    // 按消息号更新已有行或在升序位置插入新行。
    void updateRow(const Row& row)
    {
        const int existing = indexOf(row.message);
        if (existing >= 0)
        {
            _rows[existing] = row;
            const QModelIndex changed = index(existing, 0);
            emit dataChanged(changed, changed);
            return;
        }

        // 新消息号按升序插入，保持概览表按消息号排列。
        int position = 0;
        while (position < _rows.size() && _rows.at(position).message < row.message)
        {
            ++position;
        }

        beginInsertRows(QModelIndex(), position, position);
        _rows.insert(position, row);
        endInsertRows();
    }

    // 清空全部行。
    void clearRows()
    {
        if (_rows.isEmpty())
        {
            return;
        }

        beginResetModel();
        _rows.clear();
        endResetModel();
    }

    // 返回指定行对应的消息号，越界返回 -1。
    int messageNumberAt(int row) const
    {
        return row >= 0 && row < _rows.size() ? _rows.at(row).message : -1;
    }

    // 返回指定行的显示文本列表，用于复制。
    QStringList rowTexts(int row) const
    {
        if (row < 0 || row >= _rows.size())
        {
            return QStringList();
        }

        const Row& entry = _rows.at(row);
        return {QString::number(entry.message), entry.name, QString::number(entry.count),
                QStringLiteral("%1%").arg(QString::number(entry.ratio, 'f', 1)), entry.frequency,
                entry.lastTime, QString::number(entry.crcErrors), entry.sync, entry.summary};
    }

private:
    // 返回指定消息号所在行号，未找到返回 -1。
    int indexOf(int messageNumber) const
    {
        for (int row = 0; row < _rows.size(); ++row)
        {
            if (_rows.at(row).message == messageNumber)
            {
                return row;
            }
        }
        return -1;
    }

    QList<Row> _rows; // 按消息号升序排列的概览行
};

// 字段详情模型：把旧页面的两层字段树扁平化为列表，分组标题单独占一行。
class RtcmDetailModel final : public QAbstractListModel
{
    Q_OBJECT

public:
    // 字段详情角色。
    enum Role
    {
        IsGroupRole = Qt::UserRole + 1, // 是否为分组标题行
        FieldRole,                      // 字段名称
        ValueRole                       // 字段值
    };

    // 字段详情的一行。
    struct Row
    {
        bool isGroup{false}; // 是否为分组标题行
        QString field;       // 字段名称或分组名称
        QString value;       // 字段值，分组行留空
    };

    // 创建字段详情模型。
    explicit RtcmDetailModel(QObject* parent = nullptr)
        : QAbstractListModel(parent)
    {
    }

    // 返回行数，列表已扁平化，不提供子层级。
    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.isValid() ? 0 : static_cast<int>(_rows.size());
    }

    // 返回指定行的角色数据。
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= _rows.size())
        {
            return QVariant();
        }

        const Row& row = _rows.at(index.row());
        switch (role)
        {
        case IsGroupRole:
            return row.isGroup;
        case FieldRole:
            return row.field;
        case ValueRole:
            return row.value;
        default:
            return QVariant();
        }
    }

    // 返回角色名称表。
    QHash<int, QByteArray> roleNames() const override
    {
        return {{IsGroupRole, QByteArrayLiteral("isGroup")},
                {FieldRole, QByteArrayLiteral("field")},
                {ValueRole, QByteArrayLiteral("value")}};
    }

    // 用新的字段行整体替换旧内容。
    void setRows(const QList<Row>& rows)
    {
        beginResetModel();
        _rows = rows;
        endResetModel();
    }

    // 返回指定行的显示文本 {isGroup, field, value}，越界返回空表。
    QVariantList rowTexts(int row) const
    {
        if (row < 0 || row >= _rows.size())
        {
            return QVariantList();
        }

        const Row& entry = _rows.at(row);
        return {entry.isGroup, entry.field, entry.value};
    }

private:
    QList<Row> _rows; // 扁平化字段行
};

/*****************************************************
函数名称：RtcmController* RtcmController::create(QQmlEngine*, QJSEngine*)
入口参数：engine为所属 QML 引擎，scriptEngine为脚本引擎
出口参数：QML 单例使用的唯一实例
函数功能：把 main 中提前创建的实例返回给 QML，并声明由 C++ 持有
*****************************************************/
RtcmController* RtcmController::create(QQmlEngine* engine, QJSEngine* scriptEngine)
{
    if (s_instance == nullptr)
    {
        // 兜底：main 未提前创建时构造一个随应用生命周期存活的实例。
        s_instance = new RtcmController(ConnectionController::create(engine, scriptEngine),
                                       QCoreApplication::instance());
    }

    // 实例由 C++ 持有，QML 引擎销毁时不得删除。
    QQmlEngine::setObjectOwnership(s_instance, QQmlEngine::CppOwnership);
    return s_instance;
}

/*****************************************************
函数名称：RtcmController::RtcmController(ConnectionController* connection, QObject* parent)
入口参数：connection为连接状态来源，parent为父对象
出口参数：无
函数功能：创建三个列表模型与批量刷新定时器，并刷新初始状态文本与统计卡片
*****************************************************/
RtcmController::RtcmController(ConnectionController* connection, QObject* parent)
    : QObject(parent)
    , _connection(connection)
{
    s_instance = this;

    _frameModel = new RtcmFrameModel(this);
    _messageModel = new RtcmMessageModel(this);
    _detailModel = new RtcmDetailModel(this);

    _flushTimer = new QTimer(this);
    _flushTimer->setSingleShot(true);
    _flushTimer->setInterval(kFlushIntervalMilliseconds);
    connect(_flushTimer, &QTimer::timeout, this, &RtcmController::flushPendingFrames);

    // 连接状态或状态文字变化时刷新顶部提示。
    if (_connection != nullptr)
    {
        connect(_connection, &ConnectionController::connectedChanged,
                this, &RtcmController::refreshStatusText);
        connect(_connection, &ConnectionController::statusTextChanged,
                this, &RtcmController::refreshStatusText);
    }

    refreshStatusText();
    refreshSummaryCards();
    showFrameDetail(nullptr);
}

/*****************************************************
函数名称：RtcmController::~RtcmController()
入口参数：无
出口参数：无
函数功能：停止批量刷新定时器
*****************************************************/
RtcmController::~RtcmController()
{
    if (_flushTimer != nullptr)
    {
        _flushTimer->stop();
    }
}

/*****************************************************
函数名称：QAbstractItemModel* RtcmController::frames() const
入口参数：无
出口参数：帧流水模型
函数功能：返回界面使用的帧流水模型
*****************************************************/
QAbstractItemModel* RtcmController::frames() const
{
    return _frameModel;
}

/*****************************************************
函数名称：QAbstractItemModel* RtcmController::messages() const
入口参数：无
出口参数：消息概览模型
函数功能：返回界面使用的消息概览模型
*****************************************************/
QAbstractItemModel* RtcmController::messages() const
{
    return _messageModel;
}

/*****************************************************
函数名称：QAbstractItemModel* RtcmController::details() const
入口参数：无
出口参数：字段详情模型
函数功能：返回界面使用的字段详情模型
*****************************************************/
QAbstractItemModel* RtcmController::details() const
{
    return _detailModel;
}

/*****************************************************
函数名称：QVariantList RtcmController::summary() const
入口参数：无
出口参数：顶部统计卡片数据
函数功能：返回统计卡片使用的 5 项数据
*****************************************************/
QVariantList RtcmController::summary() const
{
    return _summary;
}

/*****************************************************
函数名称：QString RtcmController::statusText() const
入口参数：无
出口参数：顶部连接状态文本
函数功能：返回当前连接状态提示文字
*****************************************************/
QString RtcmController::statusText() const
{
    return _statusText;
}

/*****************************************************
函数名称：QString RtcmController::detailTitle() const
入口参数：无
出口参数：详情面板标题
函数功能：返回固定的详情面板标题
*****************************************************/
QString RtcmController::detailTitle() const
{
    return tr("帧详情");
}

/*****************************************************
函数名称：QString RtcmController::detailSubtitle() const
入口参数：无
出口参数：详情面板副标题
函数功能：返回当前详情帧的简要说明
*****************************************************/
QString RtcmController::detailSubtitle() const
{
    return _detailSubtitle;
}

/*****************************************************
函数名称：bool RtcmController::autoFollow() const
入口参数：无
出口参数：是否自动跟随最新帧
函数功能：返回自动跟随状态
*****************************************************/
bool RtcmController::autoFollow() const
{
    return _autoFollow;
}

/*****************************************************
函数名称：void RtcmController::setAutoFollow(bool autoFollow)
入口参数：autoFollow为是否自动跟随最新帧
出口参数：无
函数功能：记录自动跟随状态并通知界面
*****************************************************/
void RtcmController::setAutoFollow(bool autoFollow)
{
    if (_autoFollow == autoFollow)
    {
        return;
    }

    _autoFollow = autoFollow;
    emit autoFollowChanged();
}

/*****************************************************
函数名称：void RtcmController::appendRawData(const QByteArray& data)
入口参数：data为串口新到达的原始字节
出口参数：无
函数功能：将原始字节送入解析器，解析出的帧排队等待批量插入
*****************************************************/
void RtcmController::appendRawData(const QByteArray& data)
{
    const QList<Rtcm3Frame> frames = _parser.append(data);
    if (!frames.isEmpty())
    {
        _pendingFrames.append(frames);
    }

    if (!_flushTimer->isActive())
    {
        _flushTimer->start();
    }
}

/*****************************************************
函数名称：void RtcmController::clear()
入口参数：无
出口参数：无
函数功能：清空已解析帧、缓存与全部统计信息并复位自动跟随
*****************************************************/
void RtcmController::clear()
{
    _parser.reset();
    _pendingFrames.clear();
    _messageStats.clear();
    _frameModel->clearRows();
    _messageModel->clearRows();
    _selectedFrameIndex = -1;
    _selectedMessageNumber = -1;
    _frameSequence = 0;
    _firstFrameTime = QDateTime();
    _lastFrameTime = QDateTime();

    setAutoFollow(true);
    showFrameDetail(nullptr);
    refreshSummaryCards();
    refreshStatusText();
}

/*****************************************************
函数名称：void RtcmController::flushPendingFrames()
入口参数：无
出口参数：无
函数功能：把排队的帧批量插入帧流水，维护消息统计并刷新统计卡片与状态文本
*****************************************************/
void RtcmController::flushPendingFrames()
{
    bool appended = false;
    if (!_pendingFrames.isEmpty())
    {
        QMap<int, bool> changedMessages;
        QList<RtcmFrameModel::Row> rows;
        rows.reserve(_pendingFrames.size());

        for (const Rtcm3Frame& frame : _pendingFrames)
        {
            MessageStat& stat = _messageStats[frame.messageNumber];
            ++stat.count;
            if (!frame.crcValid)
            {
                ++stat.crcErrorCount;
            }
            if (!stat.firstTime.isValid())
            {
                stat.firstTime = frame.timestamp;
            }
            stat.lastTime = frame.timestamp;
            stat.latestFrame = frame;
            changedMessages[frame.messageNumber] = true;

            _lastFrameTime = frame.timestamp;
            if (!_firstFrameTime.isValid())
            {
                _firstFrameTime = frame.timestamp;
            }

            ++_frameSequence;
            RtcmFrameModel::Row row;
            row.sequence = _frameSequence;
            row.time = frame.timestamp.toString(QStringLiteral("HH:mm:ss.zzz"));
            row.message = frame.messageNumber;
            row.name = frame.messageName;
            row.length = frame.payloadLength;
            row.crcOk = frame.crcValid;
            row.sync = syncText(frame.syncFlag);
            row.summary = frame.summary;
            row.frame = frame;
            rows.append(row);
        }

        _pendingFrames.clear();
        _frameModel->appendRows(rows);
        appended = true;

        // 总帧数变化后所有消息的占比都会变化，因此逐行刷新整张概览表（消息种类通常只有几十种）。
        for (auto iterator = _messageStats.constBegin(); iterator != _messageStats.constEnd(); ++iterator)
        {
            updateMessageOverviewRow(iterator.key());
        }

        // 超出上限时从头部删除最旧的帧，并同步已选中行的位置。
        const int excess = _frameModel->rowCount() - kMaximumFrameRows;
        if (excess > 0)
        {
            _frameModel->removeFront(excess);
            if (_selectedFrameIndex >= 0)
            {
                _selectedFrameIndex -= excess;
                if (_selectedFrameIndex < 0)
                {
                    _selectedFrameIndex = -1;
                    setAutoFollow(true);
                    // 未选中消息号时详情面板回到未选择状态。
                    if (_selectedMessageNumber < 0)
                    {
                        showFrameDetail(nullptr);
                    }
                }
            }
        }

        // 选中的消息号有新帧到达时刷新详情，详情显示该消息的最新帧。
        if (_selectedMessageNumber >= 0 && changedMessages.contains(_selectedMessageNumber))
        {
            const auto iterator = _messageStats.constFind(_selectedMessageNumber);
            showFrameDetail(iterator == _messageStats.constEnd() ? nullptr : &iterator.value().latestFrame);
        }
    }

    refreshSummaryCards();
    refreshStatusText();
    if (appended)
    {
        emit framesAppended();
    }
}

/*****************************************************
函数名称：void RtcmController::updateMessageOverviewRow(int messageNumber)
入口参数：messageNumber为消息号
出口参数：无
函数功能：按累计统计计算并更新或插入消息概览中的一行
*****************************************************/
void RtcmController::updateMessageOverviewRow(int messageNumber)
{
    const auto statIterator = _messageStats.constFind(messageNumber);
    if (statIterator == _messageStats.constEnd())
    {
        return;
    }

    const MessageStat& stat = statIterator.value();
    RtcmMessageModel::Row row;
    row.message = messageNumber;
    row.name = stat.latestFrame.messageName;
    row.count = stat.count;
    row.ratio = _parser.frameCount() > 0 ? stat.count * 100.0 / _parser.frameCount() : 0.0;
    const qint64 span = stat.firstTime.msecsTo(stat.lastTime);
    row.frequency = stat.count < 2 || span <= 0
        ? QStringLiteral("—")
        : QString::number((stat.count - 1) * 1000.0 / span, 'f', 2);
    row.lastTime = stat.lastTime.toString(QStringLiteral("HH:mm:ss.zzz"));
    row.crcErrors = stat.crcErrorCount;
    row.sync = syncText(stat.latestFrame.syncFlag);
    row.summary = stat.latestFrame.summary;
    _messageModel->updateRow(row);
}

/*****************************************************
函数名称：void RtcmController::refreshSummaryCards()
入口参数：无
出口参数：无
函数功能：按解析器累计计数刷新顶部统计卡片数据
*****************************************************/
void RtcmController::refreshSummaryCards()
{
    const quint64 frameCount = _parser.frameCount();
    QString averageRate = QStringLiteral("—");
    if (frameCount > 0 && _firstFrameTime.isValid() && _lastFrameTime.isValid())
    {
        const qint64 span = _firstFrameTime.msecsTo(_lastFrameTime);
        if (span > 0)
        {
            averageRate = tr("%1 帧/s").arg(QString::number(frameCount * 1000.0 / span, 'f', 2));
        }
    }

    const quint64 crcErrors = _parser.crcErrorCount();
    const double crcRatio = frameCount > 0 ? crcErrors * 100.0 / frameCount : 0.0;

    QVariantList summary;
    summary.append(makeSummaryItem(tr("累计帧数"), QString::number(frameCount)));
    summary.append(makeSummaryItem(tr("平均帧率"), averageRate));
    summary.append(makeSummaryItem(tr("CRC 错误"),
                                   tr("%1（%2%）").arg(crcErrors)
                                       .arg(QString::number(crcRatio, 'f', 1))));
    summary.append(makeSummaryItem(tr("噪声字节"), QString::number(_parser.droppedByteCount())));
    summary.append(makeSummaryItem(tr("消息类型"), QString::number(_messageStats.size())));

    if (_summary == summary)
    {
        return;
    }

    _summary = summary;
    emit summaryChanged();
}

/*****************************************************
函数名称：void RtcmController::refreshStatusText()
入口参数：无
出口参数：无
函数功能：按连接控制器的连接状态刷新顶部状态文本
*****************************************************/
void RtcmController::refreshStatusText()
{
    const bool connected = _connection != nullptr && _connection->connected();
    const QString text = connected ? _connection->statusText() : tr("串口未连接");
    if (_statusText == text)
    {
        return;
    }

    _statusText = text;
    emit statusTextChanged();
}

/*****************************************************
函数名称：void RtcmController::selectFrame(int row)
入口参数：row为帧流水行号，越界表示取消选择
出口参数：无
函数功能：选中帧流水一行并展示该帧详情，选到最后一行时启用自动跟随
*****************************************************/
void RtcmController::selectFrame(int row)
{
    const RtcmFrameModel::Row* entry = _frameModel->rowAt(row);
    if (entry == nullptr)
    {
        _selectedFrameIndex = -1;
        setAutoFollow(true);
        showFrameDetail(nullptr);
        return;
    }

    _selectedFrameIndex = row;
    setAutoFollow(row >= _frameModel->rowCount() - 1);
    showFrameDetail(&entry->frame);
}

/*****************************************************
函数名称：void RtcmController::selectMessage(int row)
入口参数：row为消息概览行号，越界表示取消选择
出口参数：无
函数功能：选中消息概览一行并展示该消息最新帧的详情
*****************************************************/
void RtcmController::selectMessage(int row)
{
    const int messageNumber = _messageModel->messageNumberAt(row);
    _selectedMessageNumber = messageNumber;
    if (messageNumber < 0)
    {
        showFrameDetail(nullptr);
        return;
    }

    const auto iterator = _messageStats.constFind(messageNumber);
    showFrameDetail(iterator == _messageStats.constEnd() ? nullptr : &iterator.value().latestFrame);
}

/*****************************************************
函数名称：void RtcmController::copyRows(int kind, const QList<int>& rows)
入口参数：kind为列表种类 0 帧流水/1 消息概览/2 详情，rows为行号列表
出口参数：无
函数功能：把选中行按制表符分列、换行分行复制到剪贴板，详情列表按层级缩进
*****************************************************/
void RtcmController::copyRows(int kind, const QList<int>& rows)
{
    QList<int> sorted = rows;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

    QStringList lines;
    for (const int row : sorted)
    {
        if (kind == 0)
        {
            const QStringList cells = _frameModel->rowTexts(row);
            if (!cells.isEmpty())
            {
                lines.append(cells.join(QLatin1Char('\t')));
            }
            continue;
        }

        if (kind == 1)
        {
            const QStringList cells = _messageModel->rowTexts(row);
            if (!cells.isEmpty())
            {
                lines.append(cells.join(QLatin1Char('\t')));
            }
            continue;
        }

        if (kind == 2)
        {
            const QVariantList cells = _detailModel->rowTexts(row);
            if (cells.isEmpty())
            {
                continue;
            }

            // 分组标题行不缩进，其下字段行缩进两个空格，与旧树形复制保持一致。
            const bool isGroup = cells.at(0).toBool();
            const QString indent = isGroup ? QString() : QStringLiteral("  ");
            lines.append(indent + cells.at(1).toString() + QLatin1Char('\t')
                         + cells.at(2).toString());
        }
    }

    if (!lines.isEmpty())
    {
        QGuiApplication::clipboard()->setText(lines.join(QLatin1Char('\n')));
    }
}

/*****************************************************
函数名称：void RtcmController::showFrameDetail(const Rtcm3Frame* frame)
入口参数：frame为待展示帧，nullptr表示未选择
出口参数：无
函数功能：按分组把帧信息、解码字段与原始数据扁平化为详情行
*****************************************************/
void RtcmController::showFrameDetail(const Rtcm3Frame* frame)
{
    QList<RtcmDetailModel::Row> rows;
    if (frame == nullptr)
    {
        RtcmDetailModel::Row placeholder;
        placeholder.field = tr("未选择帧");
        placeholder.value = tr("请在左侧列表中选择一帧");
        rows.append(placeholder);
        _detailModel->setRows(rows);

        if (_detailSubtitle != tr("未选择帧"))
        {
            _detailSubtitle = tr("未选择帧");
            emit detailSubtitleChanged();
        }
        return;
    }

    // 帧信息分组。
    RtcmDetailModel::Row header;
    header.isGroup = true;
    header.field = tr("帧信息");
    rows.append(header);

    const QList<QPair<QString, QString>> headerFields = {
        {tr("到达时间"), frame->timestamp.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"))},
        {tr("消息号"), QString::number(frame->messageNumber)},
        {tr("消息名称"), frame->messageName},
        {tr("载荷长度"), tr("%1 字节").arg(frame->payloadLength)},
        {tr("CRC-24Q"),
         tr("%1（计算 %2 / 接收 %3）")
             .arg(frame->crcValid ? tr("通过") : tr("错误"))
             .arg(frame->crcComputed, 6, 16, QLatin1Char('0'))
             .arg(frame->crcReceived, 6, 16, QLatin1Char('0'))
             .toUpper()},
        {tr("Sync"), syncText(frame->syncFlag)},
        {tr("帧长度"), tr("%1 字节").arg(frame->raw.size())},
        {tr("摘要"), frame->summary}};
    for (const auto& field : headerFields)
    {
        RtcmDetailModel::Row row;
        row.field = field.first;
        row.value = field.second;
        rows.append(row);
    }

    // 解码字段按分组依次展开，同组字段共用一行分组标题。
    QString currentGroup;
    bool hasGroup = false;
    for (const Rtcm3Field& field : frame->fields)
    {
        if (!hasGroup || field.group != currentGroup)
        {
            currentGroup = field.group;
            hasGroup = true;
            RtcmDetailModel::Row group;
            group.isGroup = true;
            group.field = currentGroup.isEmpty() ? tr("字段") : currentGroup;
            rows.append(group);
        }

        RtcmDetailModel::Row row;
        row.field = field.name;
        row.value = field.value;
        rows.append(row);
    }

    // 原始数据分组，每行 16 字节。
    RtcmDetailModel::Row rawHeader;
    rawHeader.isGroup = true;
    rawHeader.field = tr("原始数据");
    rows.append(rawHeader);
    for (int offset = 0; offset < frame->raw.size(); offset += kRawBytesPerLine)
    {
        const QByteArray line = frame->raw.mid(offset, kRawBytesPerLine);
        RtcmDetailModel::Row row;
        row.field = QStringLiteral("%1").arg(offset, 4, 16, QLatin1Char('0')).toUpper();
        row.value = QString::fromLatin1(line.toHex(' ').toUpper());
        rows.append(row);
    }

    _detailModel->setRows(rows);

    const QString subtitle = tr("消息 %1 · %2 · %3")
                                 .arg(frame->messageNumber)
                                 .arg(frame->messageName)
                                 .arg(frame->timestamp.toString(QStringLiteral("HH:mm:ss.zzz")));
    if (_detailSubtitle != subtitle)
    {
        _detailSubtitle = subtitle;
        emit detailSubtitleChanged();
    }
}

#include "RtcmController.moc"
