#ifndef RTCMCONTROLLER_H
#define RTCMCONTROLLER_H

#include <QAbstractItemModel>
#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <qqmlintegration.h>

#include "protocol/Rtcm3Parser.h"

class ConnectionController;
class QJSEngine;
class QTimer;
class RtcmDetailModel;
class RtcmFrameModel;
class RtcmMessageModel;

/*****************************************************
类名称：RtcmController
类功能：RTCM3 解析页后端，接收串口原始字节并解析为帧，向界面提供帧流水、
        消息概览与字段详情三个列表模型，以及统计卡片、状态文本与详情标题
*****************************************************/
class RtcmController final : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Rtcm)
    QML_SINGLETON

    // 帧流水模型，角色：sequence,time,message,name,length,crcOk,sync,summary。
    Q_PROPERTY(QAbstractItemModel* frames READ frames CONSTANT FINAL)
    // 消息概览模型，角色：message,name,count,ratio,frequency,lastTime,crcErrors,sync,summary。
    Q_PROPERTY(QAbstractItemModel* messages READ messages CONSTANT FINAL)
    // 字段详情模型，扁平化树，角色：isGroup,field,value。
    Q_PROPERTY(QAbstractItemModel* details READ details CONSTANT FINAL)
    // 顶部统计卡片，5 项 {title, value}。
    Q_PROPERTY(QVariantList summary READ summary NOTIFY summaryChanged FINAL)
    // 顶部连接状态文本。
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged FINAL)
    // 详情面板标题。
    Q_PROPERTY(QString detailTitle READ detailTitle CONSTANT FINAL)
    // 详情面板副标题，未选择时显示“未选择帧”。
    Q_PROPERTY(QString detailSubtitle READ detailSubtitle NOTIFY detailSubtitleChanged FINAL)
    // 是否自动跟随最新帧。
    Q_PROPERTY(bool autoFollow READ autoFollow WRITE setAutoFollow NOTIFY autoFollowChanged FINAL)

public:
    // 返回 QML 单例使用的唯一实例。
    static RtcmController* create(QQmlEngine* engine, QJSEngine* scriptEngine);

    // 创建 RTCM3 解析控制器，绑定连接控制器并准备三个模型。
    explicit RtcmController(ConnectionController* connection, QObject* parent = nullptr);
    // 释放控制器并停止批量刷新定时器。
    ~RtcmController() override;

    // 返回帧流水模型。
    QAbstractItemModel* frames() const;
    // 返回消息概览模型。
    QAbstractItemModel* messages() const;
    // 返回字段详情模型。
    QAbstractItemModel* details() const;

    // 返回顶部统计卡片数据。
    QVariantList summary() const;
    // 返回顶部连接状态文本。
    QString statusText() const;
    // 返回详情面板标题。
    QString detailTitle() const;
    // 返回详情面板副标题。
    QString detailSubtitle() const;

    // 返回是否自动跟随最新帧。
    bool autoFollow() const;
    // 设置是否自动跟随最新帧。
    void setAutoFollow(bool autoFollow);

    // 接收串口原始字节并解析为 RTCM3 帧。
    void appendRawData(const QByteArray& data);

    // 清空已解析帧与全部统计信息。
    Q_INVOKABLE void clear();
    // 选中帧流水指定行，详情显示该帧。
    Q_INVOKABLE void selectFrame(int row);
    // 选中消息概览指定行，详情显示该消息的最新帧。
    Q_INVOKABLE void selectMessage(int row);
    // 复制指定列表的若干行到剪贴板：kind 取 0 帧流水、1 消息概览、2 详情。
    Q_INVOKABLE void copyRows(int kind, const QList<int>& rows);

signals:
    // 帧流水新增帧后的信号，界面据此在自动跟随时滚到底并选中最后一行。
    void framesAppended();
    // 顶部统计卡片数据变化信号。
    void summaryChanged();
    // 顶部连接状态文本变化信号。
    void statusTextChanged();
    // 详情面板副标题变化信号。
    void detailSubtitleChanged();
    // 自动跟随状态变化信号。
    void autoFollowChanged();

private:
    // 消息号的累计统计信息。
    struct MessageStat
    {
        quint64 count{0};          // 累计帧数
        quint64 crcErrorCount{0};  // CRC 错误帧数
        QDateTime firstTime;       // 首次到达时间
        QDateTime lastTime;        // 最后到达时间
        Rtcm3Frame latestFrame;    // 最新一帧
    };

    // 将待插入帧批量写入帧流水并维护统计。
    void flushPendingFrames();
    // 更新或插入消息概览中的一行。
    void updateMessageOverviewRow(int messageNumber);
    // 刷新顶部统计卡片。
    void refreshSummaryCards();
    // 刷新顶部状态文本。
    void refreshStatusText();
    // 展示指定帧的字段详情，nullptr 表示未选择。
    void showFrameDetail(const Rtcm3Frame* frame);

    ConnectionController* _connection{nullptr}; // 连接状态来源

    Rtcm3Parser _parser;              // RTCM3 字节流解析器
    QList<Rtcm3Frame> _pendingFrames; // 待插入帧流水的帧
    QMap<int, MessageStat> _messageStats; // 自清空起的消息累计统计

    RtcmFrameModel* _frameModel{nullptr};     // 帧流水模型
    RtcmMessageModel* _messageModel{nullptr}; // 消息概览模型
    RtcmDetailModel* _detailModel{nullptr};   // 字段详情模型
    QTimer* _flushTimer{nullptr};             // 批量刷新定时器

    QVariantList _summary; // 顶部统计卡片数据
    QString _statusText;   // 顶部连接状态文本
    QString _detailSubtitle; // 详情面板副标题

    quint64 _frameSequence{0}; // 帧序号计数
    QDateTime _firstFrameTime; // 首帧时间，用于统计帧率
    QDateTime _lastFrameTime;  // 最新帧时间，用于统计帧率

    int _selectedFrameIndex{-1};     // 当前选中帧在帧流水中的行号
    int _selectedMessageNumber{-1};  // 当前选中消息号

    bool _autoFollow{true}; // 是否自动跟随最新帧
};

#endif // RTCMCONTROLLER_H
