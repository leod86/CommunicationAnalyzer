#ifndef TRAFFICCONTROLLER_H
#define TRAFFICCONTROLLER_H

#include <QByteArray>
#include <QColor>
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QStringDecoder>
#include <QUrl>
#include <QVariantList>
#include <qqmlintegration.h>

class QFile;
class QJSEngine;
class QTextDocument;
class QTimer;
class TrafficHighlighter;

/*****************************************************
类名称：TrafficController
类功能：持有收发历史记录与显示文档，按显示选项把记录追加到文档中（由 TrafficTextView 显示），
        提供清除、日志、暂停滚动、速率与选中字数统计以及报文搜索定位
*****************************************************/
class TrafficController final : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Traffic)
    QML_SINGLETON

    // 数据格式：0 文本，1 HEX，2 HEX 对照，保存在 display/mode。
    Q_PROPERTY(int displayMode READ displayMode WRITE setDisplayMode NOTIFY displayModeChanged FINAL)
    // 是否显示时间，保存在 display/time。
    Q_PROPERTY(bool showTime READ showTime WRITE setShowTime NOTIFY showTimeChanged FINAL)
    // 文本是否按 UTF-8 解码，保存在 display/utf8。
    Q_PROPERTY(bool utf8 READ utf8 WRITE setUtf8 NOTIFY utf8Changed FINAL)
    // 是否显示接收数据，保存在 display/rx。
    Q_PROPERTY(bool showRx READ showRx WRITE setShowRx NOTIFY showRxChanged FINAL)
    // 是否显示发送数据，保存在 display/tx。
    Q_PROPERTY(bool showTx READ showTx WRITE setShowTx NOTIFY showTxChanged FINAL)
    // 接收窗口字号（磅值），保存在 display/fontSize。
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY fontSizeChanged FINAL)
    // 是否暂停自动滚动，运行期状态不保存。
    Q_PROPERTY(bool pauseScroll READ pauseScroll WRITE setPauseScroll NOTIFY pauseScrollChanged FINAL)
    // 是否正在写日志，由 startLog/stopLog 控制。
    Q_PROPERTY(bool logging READ logging NOTIFY loggingChanged FINAL)
    // 速率与累计字节文字，每秒刷新。
    Q_PROPERTY(QString transferText READ transferText NOTIFY transferTextChanged FINAL)
    // 选中文本的统计文字。
    Q_PROPERTY(QString selectionText READ selectionText NOTIFY selectionTextChanged FINAL)
    // 接收窗口是否没有任何可见内容。
    Q_PROPERTY(bool empty READ empty NOTIFY emptyChanged FINAL)
    // 报文搜索关键字。
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged FINAL)
    // 报文搜索结果，元素为 {blockId, text}。
    Q_PROPERTY(QVariantList searchResults READ searchResults NOTIFY searchResultsChanged FINAL)
    // 是否使用暗色配色，由 QML 绑定 Theme.dark。
    Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY darkChanged FINAL)
    // 正文颜色，由 QML 绑定 Theme.text，变化时重绘。
    Q_PROPERTY(QColor textColor READ textColor WRITE setTextColor NOTIFY textColorChanged FINAL)
    // 显示文档（QTextDocument），交给 TrafficTextView 绘制。
    Q_PROPERTY(QObject* document READ document CONSTANT FINAL)

public:
    // 返回 QML 单例使用的唯一实例。
    static TrafficController* create(QQmlEngine* engine, QJSEngine* scriptEngine);

    // 创建收发记录控制器，读取显示选项并启动速率刷新。
    // 构造函数不提供默认参数：QML 单例因此走 create() 工厂，复用 main 中构造的实例。
    explicit TrafficController(QObject* parent);
    // 释放控制器并关闭日志文件。
    ~TrafficController() override;

    // 返回数据格式。
    int displayMode() const;
    // 设置数据格式并重绘。
    void setDisplayMode(int displayMode);

    // 返回是否显示时间。
    bool showTime() const;
    // 设置是否显示时间并重绘。
    void setShowTime(bool showTime);

    // 返回文本是否按 UTF-8 解码。
    bool utf8() const;
    // 设置文本解码方式并重绘。
    void setUtf8(bool utf8);

    // 返回是否显示接收数据。
    bool showRx() const;
    // 设置是否显示接收数据并重绘。
    void setShowRx(bool showRx);

    // 返回是否显示发送数据。
    bool showTx() const;
    // 设置是否显示发送数据并重绘。
    void setShowTx(bool showTx);

    // 返回接收窗口字号。
    int fontSize() const;
    // 设置接收窗口字号并保存，范围 7~32。
    void setFontSize(int fontSize);

    // 返回是否暂停自动滚动。
    bool pauseScroll() const;
    // 设置暂停自动滚动并提示，恢复时界面滚到底部。
    void setPauseScroll(bool pauseScroll);

    // 返回是否正在写日志。
    bool logging() const;
    // 返回速率与累计字节文字。
    QString transferText() const;
    // 返回选中文本统计文字。
    QString selectionText() const;
    // 返回接收窗口是否为空。
    bool empty() const;

    // 返回报文搜索关键字。
    QString searchQuery() const;
    // 设置报文搜索关键字，150 毫秒防抖后重新高亮并刷新结果。
    void setSearchQuery(const QString& searchQuery);
    // 返回报文搜索结果。
    QVariantList searchResults() const;

    // 返回是否使用暗色配色。
    bool dark() const;
    // 设置暗色配色并重绘。
    void setDark(bool dark);
    // 返回正文颜色。
    QColor textColor() const;
    // 设置正文颜色并重绘。
    void setTextColor(const QColor& textColor);

    // 返回显示文档。
    QObject* document() const;
    // 清空显示记录、搜索状态与收发统计。
    Q_INVOKABLE void clear();
    // 在指定目录新建日志文件并开始记录，失败时提示并保持关闭。
    Q_INVOKABLE void startLog(const QUrl& folder);
    // 停止日志记录。
    Q_INVOKABLE void stopLog();
    // 返回上次使用的日志目录，未设置时为用户主目录。
    Q_INVOKABLE QUrl logDirectory() const;
    // 统计选中文本的非空白字符数。
    Q_INVOKABLE void updateSelection(int start, int end);
    // 按稳定文档块标识返回字符位置，未找到返回 -1。
    Q_INVOKABLE int blockPosition(int blockId) const;
    // 按当前记录与显示选项重新绘制文档。
    Q_INVOKABLE void rerender();

    // 设置协议着色回调与字段颜色，用于 HEX 显示时按字段着色。
    void setByteColorProvider(std::function<QList<int>(const QByteArray&)> provider,
                              const QList<QColor>& colors);

signals:
    // 数据格式变化信号。
    void displayModeChanged();
    // 时间显示变化信号。
    void showTimeChanged();
    // 解码方式变化信号。
    void utf8Changed();
    // 接收显示变化信号。
    void showRxChanged();
    // 发送显示变化信号。
    void showTxChanged();
    // 字号变化信号。
    void fontSizeChanged();
    // 暂停滚动变化信号。
    void pauseScrollChanged();
    // 日志状态变化信号。
    void loggingChanged();
    // 速率文字变化信号。
    void transferTextChanged();
    // 选中统计变化信号。
    void selectionTextChanged();
    // 空状态变化信号。
    void emptyChanged();
    // 搜索关键字变化信号。
    void searchQueryChanged();
    // 搜索结果变化信号。
    void searchResultsChanged();
    // 暗色配色变化信号。
    void darkChanged();
    // 正文颜色变化信号。
    void textColorChanged();

    // 通知界面显示提示条：kind 取 info/success/warning/error。
    void notify(const QString& kind, const QString& title, const QString& text);
    // 文档追加了新内容，界面按滚动状态决定是否跟随底部。
    void appended();
    // 文档已整体重绘。
    void rerendered();

public slots:
    // 追加一帧接收数据。
    void appendReceived(const QByteArray& data);
    // 追加一帧发送数据。
    void appendSent(const QByteArray& data);

private:
    // 一帧通讯记录。
    struct TrafficRecord
    {
        bool received{false};            // 是否为接收方向
        QDateTime timestamp;             // 记录时间
        QByteArray data;                 // 原始字节
    };

    // 一帧记录格式化后的显示内容。
    struct DisplayContent
    {
        QString text; // 文本内容
        QString hex;  // HEX 内容
    };

    // 读取显示选项（含旧键兼容）。
    void loadSettings();
    // 保存显示选项。
    void saveSettings() const;
    // 更新速率与累计字节文字。
    void updateTransferRate();
    // 更新空状态并发出变化信号。
    void updateEmptyState();
    // 按文档内容重建报文搜索结果。
    void rebuildSearchResults();
    // 立即按当前关键字重新高亮与刷新结果。
    void applySearch();
    // 通知搜索高亮器刷新页面。
    void rehighlightSearch();
    // 按当前记录与显示选项重绘文档。
    void renderAll();
    // 把待显示的记录在一个编辑块内一次性插入文档，并发出一次 appended。
    void flushPending();
    // 追加一帧记录到文档，按显示过滤与暂停滚动状态处理。
    void appendRecord(const TrafficRecord& record);
    // 按普通、HEX 或 HEX 对照模式把一帧记录插入文档末尾。
    void appendFormatted(const TrafficRecord& record, const DisplayContent& displayContent);
    // 清除收发方向解码器中残留的半个字符。
    void resetTextDecoders();
    // 文档字符数超过上限时从头部整块删除旧记录。
    void trimDocument();
    // 按 UTF-8 选项生成记录文本与 HEX 内容。
    DisplayContent formatDisplayContent(const TrafficRecord& record);
    // 按当前显示格式把一帧记录写入日志文件。
    void writeLog(const TrafficRecord& record, const DisplayContent& displayContent);
    // 按连续同色段把 HEX 文本插入文档末尾，命中字节使用字段背景色。
    void insertHexText(const QByteArray& data,
                       const QList<int>& byteColors,
                       const QList<QColor>& fieldColors);
    // 返回当前是否处于搜索保持状态。
    bool searchActive() const;

    QTextDocument* _document{nullptr};           // 显示文档
    TrafficHighlighter* _highlighter{nullptr};   // 搜索关键字高亮器
    QTimer* _searchTimer{nullptr};               // 搜索防抖计时器
    QTimer* _rateTimer{nullptr};                 // 速率刷新计时器
    QTimer* _flushTimer{nullptr};                // 待显示记录的批量刷新计时器
    QTimer* _rerenderTimer{nullptr};             // 重绘合并计时器：同一轮事件内的多次选项变化只重绘一次
    QFile* _logFile{nullptr};                    // 日志文件

    QList<TrafficRecord> _records;      // 收发历史记录
    QList<QPair<TrafficRecord, DisplayContent>> _pendingDisplay; // 等待批量插入文档的记录
    qsizetype _recordBytes{0};          // 历史记录累计字节数
    QStringDecoder _rxTextDecoder;      // 接收方向有状态文本解码器
    QStringDecoder _txTextDecoder;      // 发送方向有状态文本解码器
    int _nextBlockId{0};                // 下一个文档块编号

    std::function<QList<int>(const QByteArray&)> _byteColorProvider; // 协议着色回调
    QList<QColor> _byteColors;          // 协议字段颜色

    QVariantList _searchResults;        // 报文搜索结果
    QString _searchQuery;               // 报文搜索关键字
    QString _transferText;              // 速率与累计字节文字
    QString _selectionText;             // 选中文本统计文字
    QColor _textColor{QColor(QStringLiteral("#1B1B1B"))}; // 正文颜色

    quint64 _rxBytes{0};                // 累计接收字节数
    quint64 _txBytes{0};                // 累计发送字节数
    quint64 _lastRxBytes{0};            // 上一秒接收字节数
    quint64 _lastTxBytes{0};            // 上一秒发送字节数

    int _displayMode{0};                // 数据格式
    int _fontSize{10};                  // 接收窗口字号

    bool _showTime{true};               // 是否显示时间
    bool _utf8{true};                   // 文本是否按 UTF-8 解码
    bool _showRx{true};                 // 是否显示接收数据
    bool _showTx{true};                 // 是否显示发送数据
    bool _pauseScroll{false};           // 是否暂停自动滚动
    bool _logging{false};               // 是否正在写日志
    bool _empty{true};                  // 接收窗口是否为空
    bool _dark{false};                  // 是否使用暗色配色
};

#endif // TRAFFICCONTROLLER_H
