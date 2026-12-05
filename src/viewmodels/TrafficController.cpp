#include "viewmodels/TrafficController.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QJSEngine>
#include <QRegularExpression>
#include <QVariantMap>
#include <QSettings>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextStream>
#include <QTimer>

namespace
{
// 历史记录上限，避免高速连续接收时内存持续增长。
constexpr qsizetype kMaximumRecordCount = 10000;
// 待显示记录批量插入文档的间隔（毫秒）。
constexpr int kFlushIntervalMilliseconds = 33;
constexpr qsizetype kMaximumRecordBytes = 32 * 1024 * 1024;
// 显示文档字符数上限，超过时从头部整块删除旧记录。
constexpr int kMaximumCharacters = 4 * 1024 * 1024;
// 文档块上限。超过时一次裁掉四分之一：逐块删除会让每次插入都移动整篇文档，
// 显示文本的场景图节点全部重建，高速接收时界面卡顿。
constexpr int kMaximumBlockCount = 20000;
// 切换显示选项重绘时保留的字符数与块数：重绘需重新格式化全部内容，按上限重绘一次要数百毫秒，
// 只重绘末尾这部分把卡顿控制在 200 ms 左右，之后新数据照常累积到上限。
constexpr int kRerenderCharacters = 1024 * 1024;
constexpr int kRerenderBlockCount = 5000;
// 接收窗口字号范围，与旧接收窗口保持一致。
constexpr int kMinimumFontSize = 7;
constexpr int kMaximumFontSize = 32;
constexpr int kDefaultFontSize = 10;
// 报文搜索防抖时间，单位毫秒。
constexpr int kSearchDebounceMilliseconds = 150;
// 单例实例，由 main 在创建 QML 引擎前构造。
TrafficController* s_instance = nullptr;

/*****************************************************
函数名称：QTextCharFormat makeFormat(const QColor& color, int weight)
入口参数：color为文字颜色，weight为字重
出口参数：文字格式
函数功能：构造只设置前景色与字重的文字格式
*****************************************************/
QTextCharFormat makeFormat(const QColor& color, int weight = QFont::Normal)
{
    QTextCharFormat format;
    format.setForeground(color);
    if (weight != QFont::Normal)
    {
        format.setFontWeight(weight);
    }
    return format;
}
} // namespace

/*****************************************************
类名称：TrafficHighlighter
类功能：挂在接收文档上的搜索关键字高亮器，颜色随暗色开关变化
*****************************************************/
class TrafficHighlighter final : public QSyntaxHighlighter
{
public:
    /*****************************************************
    函数名称：TrafficHighlighter(QTextDocument* document)
    入口参数：document为接收文档
    出口参数：无
    函数功能：构造文档不区分大小写的搜索高亮器
    *****************************************************/
    explicit TrafficHighlighter(QTextDocument* document)
        : QSyntaxHighlighter(document)
    {
        _format.setFontWeight(QFont::Bold);
    }

    // 设置搜索关键字，空关键字表示不标记任何内容。
    void setKeyword(const QString& keyword)
    {
        _keyword = keyword;
        rehighlight();
    }

    // 设置高亮背景色。
    void setHighlightColor(const QColor& color)
    {
        _format.setBackground(color);
    }

protected:
    /*****************************************************
    函数名称：void highlightBlock(const QString& text)
    入口参数：text为当前文本块内容
    出口参数：无
    函数功能：在文本块内标记全部命中的关键字
    *****************************************************/
    void highlightBlock(const QString& text) override
    {
        if (_keyword.isEmpty() || text.isEmpty())
        {
            return;
        }

        int from = 0;
        while (true)
        {
            const int index = text.indexOf(_keyword, from, Qt::CaseInsensitive);
            if (index < 0)
            {
                break;
            }

            setFormat(index, _keyword.size(), _format);
            from = index + _keyword.size();
        }
    }

private:
    QTextCharFormat _format; // 命中内容的格式
    QString _keyword;        // 搜索关键字
};

/*****************************************************
函数名称：TrafficController* TrafficController::create(QQmlEngine*, QJSEngine*)
入口参数：engine为所属 QML 引擎，scriptEngine为脚本引擎
出口参数：QML 单例使用的唯一实例
函数功能：把 main 中提前创建的实例返回给 QML，并声明由 C++ 持有
*****************************************************/
TrafficController* TrafficController::create(QQmlEngine* engine, QJSEngine* scriptEngine)
{
    Q_UNUSED(engine);
    Q_UNUSED(scriptEngine);

    if (s_instance == nullptr)
    {
        // 兜底：main 未提前创建时构造一个随应用生命周期存活的实例。
        s_instance = new TrafficController(QCoreApplication::instance());
    }

    // 实例由 C++ 持有，QML 引擎销毁时不得删除。
    QQmlEngine::setObjectOwnership(s_instance, QQmlEngine::CppOwnership);
    return s_instance;
}

/*****************************************************
函数名称：TrafficController::TrafficController(QObject* parent)
入口参数：parent为父对象
出口参数：无
函数功能：读取显示选项、初始化解码器与搜索、速率刷新计时器
*****************************************************/
TrafficController::TrafficController(QObject* parent)
    : QObject(parent)
{
    s_instance = this;

    _rxTextDecoder = QStringDecoder(QStringDecoder::Utf8);
    _txTextDecoder = QStringDecoder(QStringDecoder::Utf8);

    // 控制器自己持有显示文档，由 TrafficTextView 按需排版和绘制可见部分。
    // 只读记录区不需要撤销；开启时每次插入都会留下撤销命令，内存随收发量持续增长。
    _document = new QTextDocument(this);
    _document->setUndoRedoEnabled(false);
    _highlighter = new TrafficHighlighter(_document);

    loadSettings();
    _selectionText = QStringLiteral("总计 0 字符（不含空格）");
    _transferText = QStringLiteral("↓ 0 B/s  0 B    ↑ 0 B/s  0 B");

    // 搜索输入防抖，避免连续输入时反复全文档扫描。
    _searchTimer = new QTimer(this);
    _searchTimer->setSingleShot(true);
    _searchTimer->setInterval(kSearchDebounceMilliseconds);
    connect(_searchTimer, &QTimer::timeout, this, &TrafficController::applySearch);

    // 高速接收时逐条插入会让文档布局、滚动与徽标刷新跟不上，改为每 33 ms 批量插入一次。
    _flushTimer = new QTimer(this);
    _flushTimer->setSingleShot(true);
    _flushTimer->setInterval(kFlushIntervalMilliseconds);
    connect(_flushTimer, &QTimer::timeout, this, &TrafficController::flushPending);

    // 连续修改多个显示选项（或协议着色）时合并为一次重绘。
    _rerenderTimer = new QTimer(this);
    _rerenderTimer->setSingleShot(true);
    _rerenderTimer->setInterval(0);
    connect(_rerenderTimer, &QTimer::timeout, this, [this]() {
        renderAll();
        emit rerendered();
    });

    // 每秒计算一次收发速率。
    _rateTimer = new QTimer(this);
    _rateTimer->setInterval(1000);
    connect(_rateTimer, &QTimer::timeout, this, &TrafficController::updateTransferRate);
    _rateTimer->start();
}

/*****************************************************
函数名称：TrafficController::~TrafficController()
入口参数：无
出口参数：无
函数功能：关闭日志文件并清除单例实例
*****************************************************/
TrafficController::~TrafficController()
{
    if (_logFile != nullptr && _logFile->isOpen())
    {
        _logFile->close();
    }

    if (s_instance == this)
    {
        s_instance = nullptr;
    }
}

/*****************************************************
函数名称：void TrafficController::loadSettings()
入口参数：无
出口参数：无
函数功能：读取显示格式、时间、解码与收发显示选项，并兼容旧键
*****************************************************/
void TrafficController::loadSettings()
{
    QSettings settings;

    // 旧版本只保存 display/hex 与 display/hexCompare，新版本统一保存 display/mode。
    const int storedMode = settings.value(QStringLiteral("display/mode"), -1).toInt();
    if (storedMode < 0 || storedMode > 2)
    {
        _displayMode = settings.value(QStringLiteral("display/hexCompare"), false).toBool()
            ? 2
            : (settings.value(QStringLiteral("display/hex"), false).toBool() ? 1 : 0);
    }
    else
    {
        _displayMode = storedMode;
    }

    _showTime = settings.value(QStringLiteral("display/time"), true).toBool();
    _utf8 = settings.value(QStringLiteral("display/utf8"), true).toBool();
    _showRx = settings.value(QStringLiteral("display/rx"), true).toBool();
    _showTx = settings.value(QStringLiteral("display/tx"), true).toBool();
    _fontSize = qBound(kMinimumFontSize,
                       settings.value(QStringLiteral("display/fontSize"), kDefaultFontSize).toInt(),
                       kMaximumFontSize);
}

/*****************************************************
函数名称：void TrafficController::saveSettings() const
入口参数：无
出口参数：无
函数功能：保存显示格式、时间、解码、收发显示与字号选项
*****************************************************/
void TrafficController::saveSettings() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("display/mode"), _displayMode);
    settings.setValue(QStringLiteral("display/time"), _showTime);
    settings.setValue(QStringLiteral("display/utf8"), _utf8);
    settings.setValue(QStringLiteral("display/rx"), _showRx);
    settings.setValue(QStringLiteral("display/tx"), _showTx);
    settings.setValue(QStringLiteral("display/fontSize"), _fontSize);
    // 旧键由新增的 display/mode 取代，避免下次启动回落到旧值。
    settings.remove(QStringLiteral("display/hex"));
    settings.remove(QStringLiteral("display/hexCompare"));
    settings.remove(QStringLiteral("display/ansi"));
}

/*****************************************************
函数名称：int TrafficController::displayMode() const
入口参数：无
出口参数：数据格式，0为文本，1为HEX，2为HEX对照
函数功能：返回当前数据格式
*****************************************************/
int TrafficController::displayMode() const
{
    return _displayMode;
}

/*****************************************************
函数名称：void TrafficController::setDisplayMode(int displayMode)
入口参数：displayMode为数据格式，0为文本，1为HEX，2为HEX对照
出口参数：无
函数功能：切换数据格式、保存并重绘历史记录
*****************************************************/
void TrafficController::setDisplayMode(int displayMode)
{
    const int normalized = qBound(0, displayMode, 2);
    if (_displayMode == normalized)
    {
        return;
    }

    _displayMode = normalized;
    saveSettings();
    emit displayModeChanged();
    rerender();
}

/*****************************************************
函数名称：bool TrafficController::showTime() const
入口参数：无
出口参数：是否显示时间
函数功能：返回时间显示开关
*****************************************************/
bool TrafficController::showTime() const
{
    return _showTime;
}

/*****************************************************
函数名称：void TrafficController::setShowTime(bool showTime)
入口参数：showTime为是否显示时间
出口参数：无
函数功能：设置时间显示开关、保存并重绘历史记录
*****************************************************/
void TrafficController::setShowTime(bool showTime)
{
    if (_showTime == showTime)
    {
        return;
    }

    _showTime = showTime;
    saveSettings();
    emit showTimeChanged();
    rerender();
}

/*****************************************************
函数名称：bool TrafficController::utf8() const
入口参数：无
出口参数：文本是否按UTF-8解码
函数功能：返回文本解码方式
*****************************************************/
bool TrafficController::utf8() const
{
    return _utf8;
}

/*****************************************************
函数名称：void TrafficController::setUtf8(bool utf8)
入口参数：utf8为文本是否按UTF-8解码
出口参数：无
函数功能：切换文本解码方式、保存并重绘历史记录
*****************************************************/
void TrafficController::setUtf8(bool utf8)
{
    if (_utf8 == utf8)
    {
        return;
    }

    _utf8 = utf8;
    saveSettings();
    emit utf8Changed();
    rerender();
}

/*****************************************************
函数名称：bool TrafficController::showRx() const
入口参数：无
出口参数：是否显示接收数据
函数功能：返回接收数据显示开关
*****************************************************/
bool TrafficController::showRx() const
{
    return _showRx;
}

/*****************************************************
函数名称：void TrafficController::setShowRx(bool showRx)
入口参数：showRx为是否显示接收数据
出口参数：无
函数功能：设置接收数据显示开关、保存并重绘历史记录
*****************************************************/
void TrafficController::setShowRx(bool showRx)
{
    if (_showRx == showRx)
    {
        return;
    }

    _showRx = showRx;
    saveSettings();
    emit showRxChanged();
    rerender();
}

/*****************************************************
函数名称：bool TrafficController::showTx() const
入口参数：无
出口参数：是否显示发送数据
函数功能：返回发送数据显示开关
*****************************************************/
bool TrafficController::showTx() const
{
    return _showTx;
}

/*****************************************************
函数名称：void TrafficController::setShowTx(bool showTx)
入口参数：showTx为是否显示发送数据
出口参数：无
函数功能：设置发送数据显示开关、保存并重绘历史记录
*****************************************************/
void TrafficController::setShowTx(bool showTx)
{
    if (_showTx == showTx)
    {
        return;
    }

    _showTx = showTx;
    saveSettings();
    emit showTxChanged();
    rerender();
}

/*****************************************************
函数名称：int TrafficController::fontSize() const
入口参数：无
出口参数：接收窗口字号
函数功能：返回接收窗口字号
*****************************************************/
int TrafficController::fontSize() const
{
    return _fontSize;
}

/*****************************************************
函数名称：void TrafficController::setFontSize(int fontSize)
入口参数：fontSize为目标字号
出口参数：无
函数功能：限制到有效范围后保存字号，由界面绑定更新字体
*****************************************************/
void TrafficController::setFontSize(int fontSize)
{
    const int bounded = qBound(kMinimumFontSize, fontSize, kMaximumFontSize);
    if (_fontSize == bounded)
    {
        return;
    }

    _fontSize = bounded;
    saveSettings();
    emit fontSizeChanged();
}

/*****************************************************
函数名称：bool TrafficController::pauseScroll() const
入口参数：无
出口参数：是否暂停自动滚动
函数功能：返回自动滚动暂停状态
*****************************************************/
bool TrafficController::pauseScroll() const
{
    return _pauseScroll;
}

/*****************************************************
函数名称：void TrafficController::setPauseScroll(bool pauseScroll)
入口参数：pauseScroll为是否暂停自动滚动
出口参数：无
函数功能：切换自动滚动状态并提示，数据始终继续追加
*****************************************************/
void TrafficController::setPauseScroll(bool pauseScroll)
{
    if (_pauseScroll == pauseScroll)
    {
        return;
    }

    _pauseScroll = pauseScroll;
    emit pauseScrollChanged();

    if (_pauseScroll)
    {
        emit notify(QStringLiteral("info"),
                    QStringLiteral("接收窗口"),
                    QStringLiteral("自动滚动已暂停，数据仍在实时追加"));
        return;
    }

    // 恢复时通知界面滚动到底部。
    emit appended();
    emit notify(QStringLiteral("success"),
                QStringLiteral("接收窗口"),
                QStringLiteral("自动滚动已恢复"));
}

/*****************************************************
函数名称：bool TrafficController::logging() const
入口参数：无
出口参数：是否正在写日志
函数功能：返回日志记录状态
*****************************************************/
bool TrafficController::logging() const
{
    return _logging;
}

/*****************************************************
函数名称：QString TrafficController::transferText() const
入口参数：无
出口参数：速率与累计字节文字
函数功能：返回底部状态栏显示的收发统计
*****************************************************/
QString TrafficController::transferText() const
{
    return _transferText;
}

/*****************************************************
函数名称：QString TrafficController::selectionText() const
入口参数：无
出口参数：选中文本统计文字
函数功能：返回底部状态栏显示的选中字数
*****************************************************/
QString TrafficController::selectionText() const
{
    return _selectionText;
}

/*****************************************************
函数名称：bool TrafficController::empty() const
入口参数：无
出口参数：接收窗口是否为空
函数功能：返回接收窗口空状态，供界面显示占位文字
*****************************************************/
bool TrafficController::empty() const
{
    return _empty;
}

/*****************************************************
函数名称：QString TrafficController::searchQuery() const
入口参数：无
出口参数：报文搜索关键字
函数功能：返回当前搜索关键字
*****************************************************/
QString TrafficController::searchQuery() const
{
    return _searchQuery;
}

/*****************************************************
函数名称：void TrafficController::setSearchQuery(const QString& searchQuery)
入口参数：searchQuery为搜索关键字
出口参数：无
函数功能：更新关键字并启动防抖计时，空关键字立即清除高亮
*****************************************************/
void TrafficController::setSearchQuery(const QString& searchQuery)
{
    const QString trimmed = searchQuery.trimmed();
    if (_searchQuery == trimmed)
    {
        return;
    }

    _searchQuery = trimmed;
    emit searchQueryChanged();

    if (_searchQuery.isEmpty())
    {
        _searchTimer->stop();
        applySearch();
        return;
    }

    _searchTimer->start();
}

/*****************************************************
函数名称：QVariantList TrafficController::searchResults() const
入口参数：无
出口参数：报文搜索结果
函数功能：返回搜索结果列表，元素为 {blockId, text}
*****************************************************/
QVariantList TrafficController::searchResults() const
{
    return _searchResults;
}

/*****************************************************
函数名称：bool TrafficController::dark() const
入口参数：无
出口参数：是否使用暗色配色
函数功能：返回搜索高亮等的暗色配色开关
*****************************************************/
bool TrafficController::dark() const
{
    return _dark;
}

/*****************************************************
函数名称：void TrafficController::setDark(bool dark)
入口参数：dark为是否使用暗色配色
出口参数：无
函数功能：切换暗色配色并重绘历史记录
*****************************************************/
void TrafficController::setDark(bool dark)
{
    if (_dark == dark)
    {
        return;
    }

    _dark = dark;
    emit darkChanged();
    rerender();
}

/*****************************************************
函数名称：QColor TrafficController::textColor() const
入口参数：无
出口参数：正文颜色
函数功能：返回文档正文使用的文字颜色
*****************************************************/
QColor TrafficController::textColor() const
{
    return _textColor;
}

/*****************************************************
函数名称：void TrafficController::setTextColor(const QColor& textColor)
入口参数：textColor为正文颜色
出口参数：无
函数功能：更新正文颜色并重绘历史记录
*****************************************************/
void TrafficController::setTextColor(const QColor& textColor)
{
    if (_textColor == textColor)
    {
        return;
    }

    _textColor = textColor;
    emit textColorChanged();
    rerender();
}

/*****************************************************
函数名称：QObject* TrafficController::document() const
入口参数：无
出口参数：显示文档
函数功能：返回显示文档，供 TrafficTextView 绘制
*****************************************************/
QObject* TrafficController::document() const
{
    return _document;
}

/*****************************************************
函数名称：void TrafficController::clear()
入口参数：无
出口参数：无
函数功能：清空显示记录、搜索状态与累计收发统计
*****************************************************/
void TrafficController::clear()
{
    _flushTimer->stop();
    _pendingDisplay.clear();
    _records.clear();
    _recordBytes = 0;
    _searchTimer->stop();
    resetTextDecoders();
    _nextBlockId = 0;
    if (_document != nullptr)
    {
        _document->clear();
    }

    _searchResults.clear();
    emit searchResultsChanged();

    _rxBytes = 0;
    _txBytes = 0;
    _lastRxBytes = 0;
    _lastTxBytes = 0;
    updateTransferRate();
    updateEmptyState();
    emit rerendered();
}

/*****************************************************
函数名称：void TrafficController::startLog(const QUrl& folder)
入口参数：folder为日志保存目录
出口参数：无
函数功能：在指定目录按时间命名新建日志文件并开始记录
*****************************************************/
void TrafficController::startLog(const QUrl& folder)
{
    const QString directoryPath = folder.isLocalFile() ? folder.toLocalFile() : folder.toString();
    if (directoryPath.isEmpty())
    {
        return;
    }

    if (_logFile == nullptr)
    {
        _logFile = new QFile(this);
    }

    if (_logFile->isOpen())
    {
        _logFile->close();
    }

    const QString logFileName = QDateTime::currentDateTime().toString(
        QStringLiteral("yyyyMMdd_HHmmss_zzz.log"));
    _logFile->setFileName(QDir(directoryPath).filePath(logFileName));

    // 不使用 Text 模式，避免数据中已有的 CRLF 被转换成 CR CR LF。
    if (!_logFile->open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        emit notify(QStringLiteral("error"),
                    QStringLiteral("日志记录"),
                    QStringLiteral("无法打开日志文件：%1").arg(_logFile->errorString()));
        return;
    }

    QSettings settings;
    settings.setValue(QStringLiteral("log/directory"), directoryPath);

    _logging = true;
    emit loggingChanged();
    emit notify(QStringLiteral("success"),
                QStringLiteral("日志记录"),
                QStringLiteral("日志已保存到：%1").arg(QDir::toNativeSeparators(_logFile->fileName())));
}

/*****************************************************
函数名称：void TrafficController::stopLog()
入口参数：无
出口参数：无
函数功能：关闭日志文件并提示日志记录已停止
*****************************************************/
void TrafficController::stopLog()
{
    if (_logFile != nullptr && _logFile->isOpen())
    {
        _logFile->close();
    }

    if (!_logging)
    {
        return;
    }

    _logging = false;
    emit loggingChanged();
    emit notify(QStringLiteral("info"),
                QStringLiteral("日志记录"),
                QStringLiteral("日志记录已停止"));
}

/*****************************************************
函数名称：QUrl TrafficController::logDirectory() const
入口参数：无
出口参数：日志目录
函数功能：返回上次使用的日志目录，未设置时为用户主目录
*****************************************************/
QUrl TrafficController::logDirectory() const
{
    QSettings settings;
    const QString directory = settings.value(QStringLiteral("log/directory"), QDir::homePath()).toString();
    return QUrl::fromLocalFile(directory);
}

/*****************************************************
函数名称：void TrafficController::updateSelection(int start, int end)
入口参数：start为选中起点，end为选中终点
出口参数：无
函数功能：统计选中文本的非空白字符数量并更新状态栏文字
*****************************************************/
void TrafficController::updateSelection(int start, int end)
{
    QString selectedText;
    if (_document != nullptr && end > start)
    {
        QTextCursor cursor(_document);
        cursor.setPosition(qBound(0, start, _document->characterCount() - 1));
        cursor.setPosition(qBound(0, end, _document->characterCount() - 1), QTextCursor::KeepAnchor);
        selectedText = cursor.selectedText();
    }

    qsizetype characterCount = 0;
    for (const QChar character : selectedText)
    {
        if (!character.isSpace())
        {
            ++characterCount;
        }
    }

    const QString text = QStringLiteral("总计 %1 字符（不含空格）").arg(static_cast<qint64>(characterCount));
    if (_selectionText == text)
    {
        return;
    }

    _selectionText = text;
    emit selectionTextChanged();
}

/*****************************************************
函数名称：int TrafficController::blockPosition(int blockId) const
入口参数：blockId为文档块编号
出口参数：该块首字符在文档中的位置，未找到返回 -1
函数功能：按稳定文档块编号定位报文，供搜索结果跳转使用
*****************************************************/
int TrafficController::blockPosition(int blockId) const
{
    if (_document == nullptr || blockId < 0)
    {
        return -1;
    }

    for (QTextBlock block = _document->begin(); block.isValid(); block = block.next())
    {
        if (block.userState() == blockId)
        {
            return block.position();
        }
    }

    return -1;
}

/*****************************************************
函数名称：void TrafficController::rerender()
入口参数：无
出口参数：无
函数功能：安排按当前记录与显示选项重新绘制文档，同一轮事件内的多次请求合并为一次
*****************************************************/
void TrafficController::rerender()
{
    _rerenderTimer->start();
}

/*****************************************************
函数名称：void TrafficController::setByteColorProvider(std::function<QList<int>(const QByteArray&)> provider, const QList<QColor>& colors)
入口参数：provider为按字节返回字段序号的回调，colors为字段颜色
出口参数：无
函数功能：设置协议着色回调，未设置时HEX显示不着色
*****************************************************/
void TrafficController::setByteColorProvider(std::function<QList<int>(const QByteArray&)> provider,
                                             const QList<QColor>& colors)
{
    _byteColorProvider = std::move(provider);
    _byteColors = colors;
    emit rerendered();
}

/*****************************************************
函数名称：void TrafficController::appendReceived(const QByteArray& data)
入口参数：data为接收到的字节
出口参数：无
函数功能：累计接收字节数并追加一帧接收记录
*****************************************************/
void TrafficController::appendReceived(const QByteArray& data)
{
    _rxBytes += static_cast<quint64>(data.size());
    appendRecord(TrafficRecord{true, QDateTime::currentDateTime(), data});
}

/*****************************************************
函数名称：void TrafficController::appendSent(const QByteArray& data)
入口参数：data为已发送的字节
出口参数：无
函数功能：累计发送字节数并追加一帧发送记录
*****************************************************/
void TrafficController::appendSent(const QByteArray& data)
{
    _txBytes += static_cast<quint64>(data.size());
    appendRecord(TrafficRecord{false, QDateTime::currentDateTime(), data});
}

/*****************************************************
函数名称：void TrafficController::updateTransferRate()
入口参数：无
出口参数：无
函数功能：计算并显示最近一秒收发字节率和累计字节数
*****************************************************/
void TrafficController::updateTransferRate()
{
    const quint64 rxRate = _rxBytes - _lastRxBytes;
    const quint64 txRate = _txBytes - _lastTxBytes;
    _lastRxBytes = _rxBytes;
    _lastTxBytes = _txBytes;

    const QString text = QStringLiteral("↓ %1 B/s  %2 B    ↑ %3 B/s  %4 B")
                             .arg(rxRate)
                             .arg(_rxBytes)
                             .arg(txRate)
                             .arg(_txBytes);
    if (_transferText == text)
    {
        return;
    }

    _transferText = text;
    emit transferTextChanged();
}

/*****************************************************
函数名称：void TrafficController::updateEmptyState()
入口参数：无
出口参数：无
函数功能：按文档内容更新空状态，供界面显示占位文字
*****************************************************/
void TrafficController::updateEmptyState()
{
    const bool empty = _document == nullptr || _document->isEmpty();
    if (_empty == empty)
    {
        return;
    }

    _empty = empty;
    emit emptyChanged();
}

/*****************************************************
函数名称：void TrafficController::rebuildSearchResults()
入口参数：无
出口参数：无
函数功能：按文档内容重建报文搜索结果，同一报文只保留一条
*****************************************************/
void TrafficController::rebuildSearchResults()
{
    QVariantList results;
    if (_document != nullptr && !_searchQuery.isEmpty())
    {
        QList<int> matchingBlockIds;
        QTextCursor searchCursor(_document);
        while (true)
        {
            const QTextCursor matchCursor = _document->find(_searchQuery, searchCursor);
            if (matchCursor.isNull())
            {
                break;
            }

            searchCursor = matchCursor;

            const QTextBlock block = matchCursor.block();
            if (!block.isValid() || block.userState() < 0 || matchingBlockIds.contains(block.userState()))
            {
                continue;
            }

            const QString resultText = block.text().simplified();
            if (resultText.isEmpty())
            {
                continue;
            }

            matchingBlockIds.append(block.userState());
            QVariantMap result;
            result.insert(QStringLiteral("blockId"), block.userState());
            result.insert(QStringLiteral("text"), resultText);
            results.append(result);
        }
    }

    _searchResults = results;
    emit searchResultsChanged();
}

/*****************************************************
函数名称：void TrafficController::applySearch()
入口参数：无
出口参数：无
函数功能：把当前关键字交给高亮并重建搜索结果
*****************************************************/
void TrafficController::applySearch()
{
    if (_highlighter != nullptr)
    {
        _highlighter->setHighlightColor(_dark ? QColor(QStringLiteral("#6B5B00"))
                                              : QColor(QStringLiteral("#FFF2A8")));
    }

    rehighlightSearch();
    rebuildSearchResults();
}

/*****************************************************
函数名称：void TrafficController::rehighlightSearch()
入口参数：无
出口参数：无
函数功能：把搜索关键字同步到高亮器并立即重新高亮
*****************************************************/
void TrafficController::rehighlightSearch()
{
    if (_highlighter != nullptr)
    {
        _highlighter->setKeyword(_searchQuery);
    }
}

/*****************************************************
函数名称：void TrafficController::renderAll()
入口参数：无
出口参数：无
函数功能：清空文档后按当前显示选项重新插入全部历史记录
*****************************************************/
void TrafficController::renderAll()
{
    if (_document == nullptr)
    {
        return;
    }

    // 待显示记录已在 _records 中，重绘时一并插入。
    _flushTimer->stop();
    _pendingDisplay.clear();
    _nextBlockId = 0;
    _document->clear();
    resetTextDecoders();
    // 整个重绘放在一个编辑块内，文档只在结束时做一次布局。
    // 只重绘末尾的记录：从后往前估算显示字符数（文本每字节 1 个字符、HEX 3 个、对照 4 个，另加前缀），
    // 到重绘上限为止，避免每次切换显示选项都把全部历史格式化进文档。
    const qsizetype charactersPerByte = _displayMode == 0 ? 1 : (_displayMode == 1 ? 3 : 4);
    qsizetype firstRecord = _records.size();
    qsizetype estimatedCharacters = 0;
    while (firstRecord > 0 && estimatedCharacters < kRerenderCharacters
           && _records.size() - firstRecord < kRerenderBlockCount)
    {
        --firstRecord;
        const TrafficRecord& record = _records.at(firstRecord);
        if ((record.received && !_showRx) || (!record.received && !_showTx))
        {
            continue;
        }
        estimatedCharacters += record.data.size() * charactersPerByte + 40;
    }

    QTextCursor editBlock(_document);
    editBlock.beginEditBlock();
    for (qsizetype index = firstRecord; index < _records.size(); ++index)
    {
        const TrafficRecord& record = _records.at(index);
        // 隐藏方向的记录也要经过解码器，保持跨帧 UTF-8 状态连续。
        const DisplayContent displayContent = formatDisplayContent(record);
        if ((record.received && !_showRx) || (!record.received && !_showTx))
        {
            continue;
        }

        appendFormatted(record, displayContent);
    }
    editBlock.endEditBlock();

    trimDocument();
    updateEmptyState();
    applySearch();
}

/*****************************************************
函数名称：void TrafficController::flushPending()
入口参数：无
出口参数：无
函数功能：把待显示的记录在一个编辑块内一次性插入文档，裁剪后发出一次 appended
*****************************************************/
void TrafficController::flushPending()
{
    if (_pendingDisplay.isEmpty())
    {
        return;
    }
    if (_document == nullptr)
    {
        _pendingDisplay.clear();
        return;
    }

    QTextCursor editBlock(_document);
    editBlock.beginEditBlock();
    for (const auto& pending : std::as_const(_pendingDisplay))
    {
        appendFormatted(pending.first, pending.second);
    }
    editBlock.endEditBlock();
    _pendingDisplay.clear();

    trimDocument();
    updateEmptyState();
    emit appended();

    // 搜索保持期间文档变化时重新高亮与刷新结果。
    if (searchActive())
    {
        _searchTimer->start();
    }
}

/*****************************************************
函数名称：void TrafficController::appendRecord(const TrafficRecord& record)
入口参数：record为待追加的通讯记录
出口参数：无
函数功能：裁剪历史记录后按显示选项追加到文档并写入日志
*****************************************************/
void TrafficController::appendRecord(const TrafficRecord& record)
{
    // 同时限制记录条数和总字节数，避免高速连续接收时内存持续增长。
    _records.append(record);
    _recordBytes += record.data.size();
    while (_records.size() > 1
           && (_records.size() > kMaximumRecordCount || _recordBytes > kMaximumRecordBytes))
    {
        _recordBytes -= _records.first().data.size();
        _records.removeFirst();
    }

    const DisplayContent displayContent = formatDisplayContent(record);
    const bool displayReceived = record.received && _showRx;
    const bool displaySent = !record.received && _showTx;
    if (displayReceived || displaySent)
    {
        // 先排队，由 flushPending 批量插入文档。
        _pendingDisplay.append({record, displayContent});
        if (!_flushTimer->isActive())
        {
            _flushTimer->start();
        }
    }

    // 日志记录全部收发数据，不受 RX/TX 显示过滤影响。
    if (_logging)
    {
        writeLog(record, displayContent);
    }
}

/*****************************************************
函数名称：void TrafficController::appendFormatted(const TrafficRecord& record, const DisplayContent& displayContent)
入口参数：record为原始通讯记录，displayContent为已解码的文本和HEX内容
出口参数：无
函数功能：按普通、HEX或HEX对照模式插入一帧通讯数据
*****************************************************/
void TrafficController::appendFormatted(const TrafficRecord& record, const DisplayContent& displayContent)
{
    if (_document == nullptr)
    {
        return;
    }

    const QString& textContent = displayContent.text;
    const QString& hexContent = displayContent.hex;
    const QString timestamp = record.timestamp.toString(QStringLiteral("HH:mm:ss.zzz"));

    const QTextCharFormat defaultFormat = makeFormat(_textColor);
    const QTextCharFormat timeFormat = makeFormat(_textColor, QFont::DemiBold);
    const QTextCharFormat directionFormat = makeFormat(record.received
        ? QColor(QStringLiteral("#16A34A"))
        : QColor(QStringLiteral("#2563EB")), QFont::Bold);
    const QTextCharFormat dataFormat = makeFormat(_textColor);
    const QTextCharFormat hexFormat = makeFormat(_dark ? QColor(QStringLiteral("#7FD18B"))
                                                       : QColor(QStringLiteral("#006400")),
                                                 QFont::DemiBold);

    QTextCursor cursor(_document);
    cursor.movePosition(QTextCursor::End);
    if (!_document->isEmpty())
    {
        cursor.setCharFormat(defaultFormat);
        cursor.insertBlock();
    }
    const QTextBlock firstRecordBlock = cursor.block();

    if (_showTime)
    {
        cursor.insertText(QStringLiteral("[%1]").arg(timestamp), timeFormat);
        cursor.insertText(QStringLiteral(" "), defaultFormat);
    }

    cursor.insertText(record.received ? QStringLiteral("[RX]") : QStringLiteral("[TX]"), directionFormat);
    cursor.insertText(QStringLiteral(" "), defaultFormat);

    if (_displayMode == 2)
    {
        cursor.insertText(textContent, dataFormat);
        if (!textContent.endsWith(QChar('\n')))
        {
            cursor.insertText(QStringLiteral("\n"), dataFormat);
        }
    }
    else if (_displayMode == 0)
    {
        cursor.insertText(textContent, dataFormat);
    }

    if (_displayMode == 1 || _displayMode == 2)
    {
        const QList<int> byteColors = _byteColorProvider ? _byteColorProvider(record.data) : QList<int>();
        bool hasProtocolMark = false;
        for (const int fieldIndex : byteColors)
        {
            if (fieldIndex >= 0)
            {
                hasProtocolMark = true;
                break;
            }
        }

        if (hasProtocolMark)
        {
            insertHexText(record.data, byteColors, _byteColors);
        }
        else
        {
            cursor.insertText(hexContent, hexFormat);
        }
    }

    cursor.setCharFormat(defaultFormat);

    // 一帧记录占用的若干文档块按顺序编号，供搜索结果稳定定位。
    const QTextBlock lastRecordBlock = cursor.block();
    for (QTextBlock block = firstRecordBlock; block.isValid(); block = block.next())
    {
        block.setUserState(_nextBlockId++);
        if (block == lastRecordBlock)
        {
            break;
        }
    }
}

/*****************************************************
函数名称：void TrafficController::resetTextDecoders()
入口参数：无
出口参数：无
函数功能：清除收发方向UTF-8解码器中残留的半个字符
*****************************************************/
void TrafficController::resetTextDecoders()
{
    _rxTextDecoder.resetState();
    _txTextDecoder.resetState();
}

/*****************************************************
函数名称：void TrafficController::trimDocument()
入口参数：无
出口参数：无
函数功能：接收区字符数超过上限时从头部整块删除旧记录，限制显示内存
*****************************************************/
void TrafficController::trimDocument()
{
    if (_document == nullptr
        || (_document->characterCount() <= kMaximumCharacters && _document->blockCount() <= kMaximumBlockCount))
    {
        return;
    }

    // 一次裁到上限的四分之三，避免每条新记录都触发删除。
    const int removeUntil = qMax(0, _document->characterCount() - kMaximumCharacters * 3 / 4);
    const int removeBlocks = qMax(0, _document->blockCount() - kMaximumBlockCount * 3 / 4);
    QTextBlock lastRemovedBlock = _document->begin();
    int removedBlocks = 1;
    while (lastRemovedBlock.next().isValid()
           && (lastRemovedBlock.next().position() < removeUntil || removedBlocks < removeBlocks))
    {
        lastRemovedBlock = lastRemovedBlock.next();
        ++removedBlocks;
    }

    if (!lastRemovedBlock.next().isValid())
    {
        return;
    }

    QTextCursor cursor(_document);
    cursor.setPosition(lastRemovedBlock.next().position(), QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
}

/*****************************************************
函数名称：TrafficController::DisplayContent TrafficController::formatDisplayContent(const TrafficRecord& record)
入口参数：record为原始通讯记录
出口参数：适用于文本和HEX显示的格式化内容
函数功能：按当前UTF-8选项生成接收窗口和日志可共用的数据文本
*****************************************************/
TrafficController::DisplayContent TrafficController::formatDisplayContent(const TrafficRecord& record)
{
    DisplayContent displayContent;
    if (_utf8)
    {
        // 按方向使用有状态解码器，被断帧切开的多字节字符在下一帧补齐后再显示。
        QStringDecoder& decoder = record.received ? _rxTextDecoder : _txTextDecoder;
        displayContent.text = decoder.decode(record.data);
    }
    else
    {
        displayContent.text = QString::fromLatin1(record.data);
    }

    displayContent.hex = QString::fromLatin1(record.data.toHex(' ').toUpper());
    displayContent.text.replace(QChar(0x1B), QStringLiteral("\\x1B"));
    // Windows文本剪贴板以空字符结尾，直接保留0x00会导致全选复制在此处截断。
    displayContent.text.replace(QChar::Null, QStringLiteral("\\x00"));
    return displayContent;
}

/*****************************************************
函数名称：void TrafficController::writeLog(const TrafficRecord& record, const DisplayContent& displayContent)
入口参数：record为待记录通讯数据，displayContent为已解码的文本和HEX内容
出口参数：无
函数功能：按当前接收区显示格式将时间、方向和数据写入日志文件
*****************************************************/
void TrafficController::writeLog(const TrafficRecord& record, const DisplayContent& displayContent)
{
    if (_logFile == nullptr || !_logFile->isOpen())
    {
        return;
    }

    // 日志始终带时间戳，不随界面时间显示开关变化。
    QString logContent = QStringLiteral("[%1] ").arg(
        record.timestamp.toString(QStringLiteral("HH:mm:ss.zzz")));
    logContent += record.received ? QStringLiteral("[RX] ") : QStringLiteral("[TX] ");

    if (_displayMode == 2)
    {
        logContent += displayContent.text;
        if (!displayContent.text.endsWith(QChar('\n')))
        {
            logContent += QStringLiteral("\r\n");
        }
        logContent += displayContent.hex;
    }
    else if (_displayMode == 1)
    {
        logContent += displayContent.hex;
    }
    else
    {
        logContent += displayContent.text;
    }

    QTextStream stream(_logFile);
    stream << logContent << "\r\n";
    stream.flush();
}

/*****************************************************
函数名称：void TrafficController::insertHexText(const QByteArray& data, const QList<int>& byteColors, const QList<QColor>& fieldColors)
入口参数：data为原始字节，byteColors为每字节命中的字段序号，fieldColors为字段颜色
出口参数：无
函数功能：按连续同色段把HEX文本插入文档末尾，命中字节使用字段背景色
*****************************************************/
void TrafficController::insertHexText(const QByteArray& data,
                                      const QList<int>& byteColors,
                                      const QList<QColor>& fieldColors)
{
    if (_document == nullptr)
    {
        return;
    }

    // 默认HEX格式与追加记录时的HEX文字格式一致。
    const QTextCharFormat baseFormat = makeFormat(_dark ? QColor(QStringLiteral("#7FD18B"))
                                                       : QColor(QStringLiteral("#006400")),
                                                 QFont::DemiBold);
    QTextCursor cursor(_document);
    cursor.movePosition(QTextCursor::End);

    const int byteCount = data.size();
    int index = 0;
    while (index < byteCount)
    {
        const int fieldIndex = index < byteColors.size() ? byteColors.at(index) : -1;
        int runEnd = index + 1;
        while (runEnd < byteCount
               && (runEnd < byteColors.size() ? byteColors.at(runEnd) : -1) == fieldIndex)
        {
            ++runEnd;
        }

        QString runText;
        runText.reserve((runEnd - index) * 3);
        for (int byteIndex = index; byteIndex < runEnd; ++byteIndex)
        {
            if (byteIndex > 0)
            {
                runText.append(QLatin1Char(' '));
            }
            const int value = static_cast<quint8>(data.at(byteIndex));
            runText.append(QStringLiteral("%1").arg(value, 2, 16, QLatin1Char('0')).toUpper());
        }

        QTextCharFormat runFormat = baseFormat;
        if (fieldIndex >= 0 && fieldIndex < fieldColors.size())
        {
            const QColor color = fieldColors.at(fieldIndex);
            runFormat.setBackground(color);
            runFormat.setForeground(color.lightness() < 128 ? QColor(Qt::white) : QColor(Qt::black));
        }
        cursor.insertText(runText, runFormat);
        index = runEnd;
    }
}

/*****************************************************
函数名称：bool TrafficController::searchActive() const
入口参数：无
出口参数：是否处于搜索保持状态
函数功能：判断当前是否需要保持滚动位置并刷新搜索结果
*****************************************************/
bool TrafficController::searchActive() const
{
    return !_searchQuery.isEmpty();
}
