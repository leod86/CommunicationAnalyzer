#ifndef STRESSRUNNER_H
#define STRESSRUNNER_H

#include <QByteArray>
#include <QElapsedTimer>
#include <QFile>
#include <QList>
#include <QObject>
#include <QRandomGenerator>
#include <QString>
#include <QStringList>

#include <functional>

class QTimer;
class QQmlApplicationEngine;
class ConnectionController;
class TrafficController;
class ProtocolController;
class RtcmController;

/*****************************************************
类名称：StressRunner
类功能：仅压力测试构建（COMMUNICATION_ANALYZER_STRESS）编入的压力注入器。按场景向真实界面持续注入
        合成收发数据与 RTCM3 帧、反复操作各功能，每秒记录资源占用与事件循环延迟，
        结束时写出 summary.txt，stderr 打印 STRESS PASS / STRESS FAIL 并以 0/1 退出
*****************************************************/
class StressRunner final : public QObject
{
    Q_OBJECT

public:
    // 创建压力注入器，保存 QML 引擎与控制器指针。
    StressRunner(QQmlApplicationEngine* engine, ConnectionController* connection, TrafficController* traffic,
                 ProtocolController* protocol, RtcmController* rtcm, QObject* parent = nullptr);
    // 释放压力注入器，恢复原有的 Qt 消息处理器。
    ~StressRunner() override;

    // 读取环境变量、创建输出目录并开始运行场景。
    void start();

private:
    // 单个阶段的统计。
    struct PhaseStats
    {
        QString name;                // 阶段名
        double seconds{0.0};         // 实际时长（秒）
        quint64 injectedBytes{0};    // 注入字节数
        double peakPrivateMb{0.0};   // 峰值私有内存（MB）
        double endPrivateMb{0.0};    // 结束时私有内存（MB）
        double peakWorkingSetMb{0.0}; // 峰值工作集（MB）
        qint64 maxLagMs{0};          // 最大事件循环延迟（毫秒）
        qint64 p99LagMs{0};          // P99 事件循环延迟（毫秒）
        int warnings{0};             // 本阶段 Qt 警告条数
    };

    // 启动下一个阶段，队列为空时收尾。
    void nextPhase();
    // 结束当前阶段并记录统计。
    void endPhase();
    // 停止并销毁本阶段的动作定时器，正在记录日志时关闭日志。
    void stopPhaseTimers();
    // 按阶段名安排注入与操作定时器。
    void schedulePhase(const QString& name);
    // 注册一个本阶段的周期动作。
    void every(int intervalMs, const std::function<void()>& action);
    // 注册一个按速率执行的动作：16 毫秒节拍内按已过时间补足应执行次数，不受系统定时器精度限制。
    void atRate(double perSecond, const std::function<void()>& action);
    // 收尾：判定、写出 summary.txt 并退出。
    void finish();

    // 注入一条文本行（received 为真时为接收）。
    void injectTextLine(bool received);
    // 注入 4 KB 随机二进制接收数据。
    void injectFloodChunk();
    // 生成一帧 RTCM3（可能带坏 CRC 或垃圾字节）并切块注入。
    void injectRtcm();
    // 随机修改协议配置。
    void mutateProtocol();
    // 随机执行一项界面操作。
    void churnUi(int action);
    // 恢复界面默认状态：浅色、第一页、面板在底部且展开。
    void restoreUi();

    // 返回根窗口对象。
    QObject* rootObject() const;
    // 返回 QML 模块 App 中的单例。
    QObject* singleton(const char* typeName) const;
    // 返回串口监视页的布局设置对象。
    QObject* layoutObject() const;
    // 返回 [low, high] 内的随机整数。
    int randomBetween(int low, int high);

    // 每秒采样资源并写 metrics.csv。
    void onMetricsTick();
    // 10 毫秒延迟探测。
    void onLagProbe();
    // Qt 消息处理器：写 messages.log 并统计警告。
    static void messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message);

    QQmlApplicationEngine* _engine{nullptr};  // QML 引擎
    ConnectionController* _connection{nullptr}; // 连接控制器，用于发提示
    TrafficController* _traffic{nullptr};     // 收发记录控制器
    ProtocolController* _protocol{nullptr};   // 协议配置控制器
    RtcmController* _rtcm{nullptr};           // RTCM3 解析控制器

    QRandomGenerator _random{20261205u};      // 固定种子，便于复现
    QString _outDir;                          // 输出目录
    QStringList _queue;                       // 待运行阶段
    int _phaseSeconds{60};                    // 普通阶段时长（秒）
    int _soakSeconds{600};                    // soak 时长（秒）

    QElapsedTimer _clock;                     // 全程计时
    QFile _metricsFile;                       // metrics.csv
    QTimer* _metricsTimer{nullptr};           // 每秒采样定时器
    QTimer* _lagTimer{nullptr};               // 延迟探测定时器
    QList<QTimer*> _phaseTimers;              // 本阶段的动作定时器
    qint64 _lastProbeMs{0};                   // 上次延迟探测时刻

    PhaseStats _current;                      // 当前阶段统计
    qint64 _phaseStartMs{0};                  // 当前阶段开始时刻
    QList<qint64> _lagSamples;                // 本阶段延迟样本
    qint64 _windowMaxLagMs{0};                // 本秒内最大延迟
    QList<PhaseStats> _finished;              // 已完成阶段
    QList<QPair<double, double>> _soakMemory; // soak 中（秒, 私有内存 MB）
    QByteArray _recentText;                   // 最近接收文本，供搜索取样
    QByteArray _rtcmPending;                  // 待切块注入的 RTCM 数据
    int _soakIndex{0};                        // soak 当前子阶段序号
    int _uiCounter{0};                        // 界面操作计数，用于提示文字
    QStringList _failures;                    // 失败原因
    qint64 _lastCpuMs{-1};                    // 上次 CPU 采样时刻
    quint64 _lastCpu100ns{0};                 // 上次累计 CPU 时间（100 纳秒）
    bool _done{false};                        // 是否已收尾
};

#endif // STRESSRUNNER_H
