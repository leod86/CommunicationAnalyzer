#include "stress/StressRunner.h"

#include "protocol/Rtcm3Parser.h"
#include "viewmodels/ConnectionController.h"
#include "viewmodels/ProtocolController.h"
#include "viewmodels/RtcmController.h"
#include "viewmodels/TrafficController.h"

#include <QAbstractItemModel>
#include <QColor>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QMutex>
#include <QQmlApplicationEngine>
#include <QTextStream>
#include <QThread>
#include <QTimer>
#include <QUrl>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <iterator>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX // MSVC 下避免 windows.h 的 min/max 宏与 std::min/max 冲突
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace
{
// 注入速率（次/秒）与 soak 子阶段时长。
constexpr double kRxLinesPerSecond = 100.0;
constexpr double kTxLinesPerSecond = 20.0;
constexpr double kFloodChunksPerSecond = 50.0; // 4 KB × 50 = 200 KB/s，约 2 Mbps 串口满载
constexpr double kRtcmFramesPerSecond = 200.0;
constexpr int kRateTickMs = 16;
constexpr int kSoakSliceMs = 30000;
// 判定阈值。
constexpr qint64 kMaxP99LagMs = 200;
constexpr double kSoakGrowthRatio = 1.15;
constexpr double kSoakGrowthMb = 30.0;
// RTCM 测试消息号。
const int kRtcmMessages[] = {1005, 1074, 1077, 1084, 1094, 1124, 1230};
// soak 轮换的子阶段。
const QStringList kSoakSlices = {QStringLiteral("traffic"), QStringLiteral("rtcm"), QStringLiteral("protocol"),
                                 QStringLiteral("ui")};

// 消息日志与计数（消息处理器为静态函数，可能在其他线程调用）。
QMutex gMessageMutex;
QFile* gMessageFile = nullptr;
QtMessageHandler gPreviousHandler = nullptr;
int gWarnings = 0;
int gCriticals = 0;
QStringList gBadMessages;

// 进程资源采样。
struct ResourceSample
{
    double workingSetMb{0.0};
    double privateMb{0.0};
    quint32 handles{0};
    quint32 gdiObjects{0};
    quint32 userObjects{0};
    quint64 cpu100ns{0};
};

// 读取当前进程的内存、句柄与累计 CPU 时间。
ResourceSample sampleProcess()
{
    ResourceSample sample;
#ifdef Q_OS_WIN
    const HANDLE process = GetCurrentProcess();
    PROCESS_MEMORY_COUNTERS_EX counters{};
    if (GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters)))
    {
        sample.workingSetMb = counters.WorkingSetSize / 1048576.0;
        sample.privateMb = counters.PrivateUsage / 1048576.0;
    }
    DWORD handles = 0;
    if (GetProcessHandleCount(process, &handles))
    {
        sample.handles = handles;
    }
    sample.gdiObjects = GetGuiResources(process, GR_GDIOBJECTS);
    sample.userObjects = GetGuiResources(process, GR_USEROBJECTS);
    FILETIME creation{};
    FILETIME exitTime{};
    FILETIME kernel{};
    FILETIME user{};
    if (GetProcessTimes(process, &creation, &exitTime, &kernel, &user))
    {
        const auto toValue = [](const FILETIME& time) {
            return (static_cast<quint64>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
        };
        sample.cpu100ns = toValue(kernel) + toValue(user);
    }
#endif
    return sample;
}

// 返回目录下所有文件的总大小。
qint64 directorySize(const QString& path)
{
    qint64 total = 0;
    QDirIterator iterator(path, QDir::Files, QDirIterator::Subdirectories);
    while (iterator.hasNext())
    {
        iterator.next();
        total += iterator.fileInfo().size();
    }
    return total;
}
}

/*****************************************************
函数名称：StressRunner::StressRunner(...)
入口参数：engine为QML引擎，connection/traffic/protocol/rtcm为各控制器，parent为父对象
出口参数：无
函数功能：保存引擎与控制器指针
*****************************************************/
StressRunner::StressRunner(QQmlApplicationEngine* engine, ConnectionController* connection, TrafficController* traffic,
                           ProtocolController* protocol, RtcmController* rtcm, QObject* parent)
    : QObject(parent), _engine(engine), _connection(connection), _traffic(traffic), _protocol(protocol), _rtcm(rtcm)
{
}

/*****************************************************
函数名称：StressRunner::~StressRunner()
入口参数：无
出口参数：无
函数功能：恢复原有的 Qt 消息处理器并关闭消息日志
*****************************************************/
StressRunner::~StressRunner()
{
    if (gMessageFile != nullptr)
    {
        qInstallMessageHandler(gPreviousHandler);
        QMutexLocker locker(&gMessageMutex);
        delete gMessageFile;
        gMessageFile = nullptr;
    }
}

/*****************************************************
函数名称：void StressRunner::start()
入口参数：无
出口参数：无
函数功能：读取环境变量、准备输出文件与监测定时器，1 秒后开始第一个阶段
*****************************************************/
void StressRunner::start()
{
    const QString scenario = qEnvironmentVariable("CA_STRESS").trimmed().toLower();
    bool ok = false;
    const int seconds = qEnvironmentVariableIntValue("CA_STRESS_SECONDS", &ok);
    if (ok && seconds > 0)
    {
        _phaseSeconds = seconds;
        _soakSeconds = seconds;
    }

    const QStringList phases = {QStringLiteral("traffic"), QStringLiteral("flood"), QStringLiteral("rtcm"),
                                QStringLiteral("protocol"), QStringLiteral("ui"), QStringLiteral("soak"),
                                QStringLiteral("idle")};
    if (scenario == QStringLiteral("all"))
    {
        _queue = phases.mid(0, 5);
    }
    else if (phases.contains(scenario))
    {
        _queue = {scenario};
    }
    else
    {
        _failures << QStringLiteral("未知场景 CA_STRESS=%1").arg(scenario);
    }

    _outDir = qEnvironmentVariable("CA_STRESS_OUT");
    if (_outDir.isEmpty())
    {
        _outDir = QDir::tempPath() + QStringLiteral("/ca-stress/")
                  + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    }
    QDir().mkpath(_outDir);

    gMessageFile = new QFile(_outDir + QStringLiteral("/messages.log"));
    gMessageFile->open(QIODevice::WriteOnly | QIODevice::Text);
    gPreviousHandler = qInstallMessageHandler(&StressRunner::messageHandler);

    _metricsFile.setFileName(_outDir + QStringLiteral("/metrics.csv"));
    _metricsFile.open(QIODevice::WriteOnly | QIODevice::Text);
    _metricsFile.write("elapsed_s,phase,working_set_mb,private_mb,handles,gdi_objects,user_objects,"
                       "cpu_percent,max_lag_ms,injected_bytes\n");

    _clock.start();
    _lastProbeMs = 0;
    _lagTimer = new QTimer(this);
    _lagTimer->setTimerType(Qt::PreciseTimer);
    connect(_lagTimer, &QTimer::timeout, this, &StressRunner::onLagProbe);
    _lagTimer->start(10);
    _metricsTimer = new QTimer(this);
    connect(_metricsTimer, &QTimer::timeout, this, &StressRunner::onMetricsTick);
    _metricsTimer->start(1000);

    std::fprintf(stderr, "STRESS start: scenario=%s seconds=%d out=%s\n", qPrintable(scenario), _phaseSeconds,
                 qPrintable(QDir::toNativeSeparators(_outDir)));
    std::fflush(stderr);
    QTimer::singleShot(1000, this, &StressRunner::nextPhase);
}

/*****************************************************
函数名称：void StressRunner::nextPhase()
入口参数：无
出口参数：无
函数功能：开始队列中的下一个阶段，并在阶段时长后结束它；队列为空时收尾
*****************************************************/
void StressRunner::nextPhase()
{
    if (_queue.isEmpty())
    {
        finish();
        return;
    }

    _current = PhaseStats{};
    _current.name = _queue.takeFirst();
    _phaseStartMs = _clock.elapsed();
    _lagSamples.clear();
    {
        QMutexLocker locker(&gMessageMutex);
        _current.warnings = gWarnings;
    }

    std::fprintf(stderr, "STRESS phase %s\n", qPrintable(_current.name));
    std::fflush(stderr);
    const bool soak = _current.name == QStringLiteral("soak");
    if (soak)
    {
        // soak：traffic → rtcm → protocol → ui 每 30 秒轮换。
        _soakIndex = 0;
        schedulePhase(kSoakSlices.at(0));
        auto* rotate = new QTimer(this);
        connect(rotate, &QTimer::timeout, this, [this, rotate]() {
            if (_current.name != QStringLiteral("soak"))
            {
                rotate->stop();
                rotate->deleteLater();
                return;
            }
            stopPhaseTimers();
            if (kSoakSlices.at(_soakIndex % kSoakSlices.size()) == QStringLiteral("ui"))
            {
                restoreUi();
            }
            ++_soakIndex;
            schedulePhase(kSoakSlices.at(_soakIndex % kSoakSlices.size()));
        });
        rotate->start(kSoakSliceMs);
    }
    else
    {
        schedulePhase(_current.name);
    }

    QTimer::singleShot((soak ? _soakSeconds : _phaseSeconds) * 1000, this, &StressRunner::endPhase);
}

/*****************************************************
函数名称：void StressRunner::every(int intervalMs, const std::function<void()>& action)
入口参数：intervalMs为周期（毫秒），action为周期动作
出口参数：无
函数功能：注册一个本阶段的周期动作，阶段结束时统一销毁
*****************************************************/
void StressRunner::every(int intervalMs, const std::function<void()>& action)
{
    auto* timer = new QTimer(this);
    if (intervalMs < 20)
    {
        timer->setTimerType(Qt::PreciseTimer);
    }
    connect(timer, &QTimer::timeout, this, action);
    timer->start(intervalMs);
    _phaseTimers.append(timer);
}

/*****************************************************
函数名称：void StressRunner::atRate(double perSecond, const std::function<void()>& action)
入口参数：perSecond为每秒执行次数，action为动作
出口参数：无
函数功能：16 毫秒节拍内按已过时间补足应执行次数；单拍最多补 0.25 秒的量，处理不过来时不无限堆积
*****************************************************/
void StressRunner::atRate(double perSecond, const std::function<void()>& action)
{
    auto* timer = new QTimer(this);
    timer->setTimerType(Qt::PreciseTimer);
    auto started = std::make_shared<QElapsedTimer>();
    auto done = std::make_shared<qint64>(0);
    started->start();
    const qint64 maxPerTick = std::max<qint64>(1, static_cast<qint64>(perSecond / 4.0));
    connect(timer, &QTimer::timeout, this, [started, done, perSecond, maxPerTick, action]() {
        const qint64 due = static_cast<qint64>(started->elapsed() * perSecond / 1000.0);
        qint64 count = due - *done;
        // 落后超过一拍上限时丢弃欠账，速率不足会体现在注入字节数里。
        if (count > maxPerTick)
        {
            *done = due - maxPerTick;
            count = maxPerTick;
        }
        for (; count > 0; --count)
        {
            action();
            ++*done;
        }
    });
    timer->start(kRateTickMs);
    _phaseTimers.append(timer);
}

/*****************************************************
函数名称：void StressRunner::schedulePhase(const QString& name)
入口参数：name为阶段名
出口参数：无
函数功能：按阶段安排数据注入与功能操作
*****************************************************/
void StressRunner::schedulePhase(const QString& name)
{
    if (name == QStringLiteral("traffic") || name == QStringLiteral("protocol"))
    {
        atRate(kRxLinesPerSecond, [this]() { injectTextLine(true); });
        atRate(kTxLinesPerSecond, [this]() { injectTextLine(false); });
    }

    if (name == QStringLiteral("traffic"))
    {
        const QString logDir = _outDir + QStringLiteral("/logs");
        QDir().mkpath(logDir);
        _traffic->startLog(QUrl::fromLocalFile(logDir));
        every(5000, [this]() {
            _traffic->setDisplayMode((_traffic->displayMode() + 1) % 3);
            _traffic->setShowTime(_random.bounded(2) == 0);
            _traffic->setUtf8(_random.bounded(2) == 0);
            _traffic->setShowRx(_random.bounded(4) != 0);
            _traffic->setShowTx(_random.bounded(4) != 0);
        });
        every(7000, [this]() { _traffic->setPauseScroll(!_traffic->pauseScroll()); });
        every(3000, [this]() {
            if (_random.bounded(3) == 0 || _recentText.size() < 8)
            {
                _traffic->setSearchQuery(QString());
                return;
            }
            const int at = _random.bounded(static_cast<int>(_recentText.size()) - 4);
            _traffic->setSearchQuery(QString::fromLatin1(_recentText.mid(at, 4)));
        });
    }
    else if (name == QStringLiteral("flood"))
    {
        _traffic->setDisplayMode(1);
        _traffic->setShowRx(true);
        _traffic->setPauseScroll(false);
        _traffic->setSearchQuery(QString());
        atRate(kFloodChunksPerSecond, [this]() { injectFloodChunk(); });
    }
    else if (name == QStringLiteral("rtcm"))
    {
        atRate(kRtcmFramesPerSecond, [this]() { injectRtcm(); });
        every(4000, [this]() {
            const int frames = _rtcm->frames()->rowCount();
            if (frames > 0)
            {
                _rtcm->selectFrame(_random.bounded(frames));
            }
            const int messages = _rtcm->messages()->rowCount();
            if (messages > 0)
            {
                _rtcm->selectMessage(_random.bounded(messages));
            }
        });
        every(20000, [this]() { _rtcm->clear(); });
    }
    else if (name == QStringLiteral("protocol"))
    {
        every(2000, [this]() { mutateProtocol(); });
    }
    else if (name == QStringLiteral("ui"))
    {
        atRate(kTxLinesPerSecond, [this]() { injectTextLine(true); });
        every(1500, [this]() { churnUi(0); });
        every(4000, [this]() { churnUi(1); });
        every(3000, [this]() { churnUi(2); });
        every(2000, [this]() { churnUi(3); });
        every(6000, [this]() { churnUi(4); });
    }
}

/*****************************************************
函数名称：void StressRunner::stopPhaseTimers()
入口参数：无
出口参数：无
函数功能：停止并销毁本阶段的动作定时器，正在记录日志时关闭日志
*****************************************************/
void StressRunner::stopPhaseTimers()
{
    for (QTimer* timer : std::as_const(_phaseTimers))
    {
        timer->stop();
        timer->deleteLater();
    }
    _phaseTimers.clear();
    _rtcmPending.clear();
    if (_traffic->logging())
    {
        _traffic->stopLog();
    }
}

/*****************************************************
函数名称：void StressRunner::endPhase()
入口参数：无
出口参数：无
函数功能：结束当前阶段，做阶段清理与判定并记录统计，稍后开始下一阶段
*****************************************************/
void StressRunner::endPhase()
{
    const QString name = _current.name;
    stopPhaseTimers();

    if (name == QStringLiteral("traffic") && directorySize(_outDir + QStringLiteral("/logs")) <= 0)
    {
        _failures << QStringLiteral("traffic：日志目录为空，日志记录未写出数据");
    }
    if (name == QStringLiteral("flood"))
    {
        _traffic->clear();
    }
    if (name == QStringLiteral("ui") || name == QStringLiteral("soak"))
    {
        restoreUi();
    }

    const ResourceSample sample = sampleProcess();
    _current.seconds = (_clock.elapsed() - _phaseStartMs) / 1000.0;
    _current.endPrivateMb = sample.privateMb;
    QList<qint64> lags = _lagSamples;
    std::sort(lags.begin(), lags.end());
    if (!lags.isEmpty())
    {
        _current.maxLagMs = lags.last();
        _current.p99LagMs = lags.at(std::min<qsizetype>(lags.size() - 1, lags.size() * 99 / 100));
    }
    {
        QMutexLocker locker(&gMessageMutex);
        _current.warnings = gWarnings - _current.warnings;
    }
    if (_current.p99LagMs > kMaxP99LagMs)
    {
        _failures << QStringLiteral("%1：P99 事件循环延迟 %2 ms 超过 %3 ms")
                         .arg(name)
                         .arg(_current.p99LagMs)
                         .arg(kMaxP99LagMs);
    }
    _finished.append(_current);
    _current.name.clear();
    QTimer::singleShot(500, this, &StressRunner::nextPhase);
}

/*****************************************************
函数名称：void StressRunner::finish()
入口参数：无
出口参数：无
函数功能：完成全部阶段后做整体判定，写出 summary.txt 并以 0/1 退出程序
*****************************************************/
void StressRunner::finish()
{
    if (_done)
    {
        return;
    }
    _done = true;
    _metricsTimer->stop();
    _lagTimer->stop();

    // soak 内存增长：后 20% 时间的平均私有内存与 20%~40% 区间比较。
    if (_soakMemory.size() >= 10)
    {
        const double total = _soakMemory.last().first;
        double early = 0.0;
        double late = 0.0;
        int earlyCount = 0;
        int lateCount = 0;
        for (const auto& point : std::as_const(_soakMemory))
        {
            if (point.first >= total * 0.2 && point.first < total * 0.4)
            {
                early += point.second;
                ++earlyCount;
            }
            else if (point.first >= total * 0.8)
            {
                late += point.second;
                ++lateCount;
            }
        }
        if (earlyCount > 0 && lateCount > 0)
        {
            early /= earlyCount;
            late /= lateCount;
            if (late > early * kSoakGrowthRatio && late - early > kSoakGrowthMb)
            {
                _failures << QStringLiteral("soak：私有内存持续增长 %1 MB → %2 MB")
                                 .arg(early, 0, 'f', 1)
                                 .arg(late, 0, 'f', 1);
            }
        }
    }

    int warnings = 0;
    int criticals = 0;
    QStringList bad;
    {
        QMutexLocker locker(&gMessageMutex);
        warnings = gWarnings;
        criticals = gCriticals;
        bad = gBadMessages;
    }
    if (criticals > 0)
    {
        _failures << QStringLiteral("出现 %1 条 critical 消息").arg(criticals);
    }
    if (!bad.isEmpty())
    {
        _failures << QStringLiteral("出现 %1 条 QML 错误类警告（见 summary.txt 样本）").arg(bad.size());
    }

    QFile summaryFile(_outDir + QStringLiteral("/summary.txt"));
    summaryFile.open(QIODevice::WriteOnly | QIODevice::Text);
    QTextStream out(&summaryFile);
    out.setEncoding(QStringConverter::Utf8);
    out << QStringLiteral("通讯协议分析仪压力测试  ") << QDateTime::currentDateTime().toString(Qt::ISODate) << "\n";
    out << QStringLiteral("版本 ") << QCoreApplication::applicationVersion() << QStringLiteral("，输出目录 ")
        << QDir::toNativeSeparators(_outDir) << "\n\n";
    out << QStringLiteral("阶段      时长s  注入MB  峰值工作集MB  峰值私有MB  结束私有MB  最大/P99延迟ms  警告\n");
    for (const PhaseStats& phase : std::as_const(_finished))
    {
        out << QStringLiteral("%1 %2 %3 %4 %5 %6 %7 %8\n")
                   .arg(phase.name, -9)
                   .arg(phase.seconds, 6, 'f', 1)
                   .arg(phase.injectedBytes / 1048576.0, 7, 'f', 2)
                   .arg(phase.peakWorkingSetMb, 13, 'f', 1)
                   .arg(phase.peakPrivateMb, 11, 'f', 1)
                   .arg(phase.endPrivateMb, 11, 'f', 1)
                   .arg(QStringLiteral("%1/%2").arg(phase.maxLagMs).arg(phase.p99LagMs), 15)
                   .arg(phase.warnings, 5);
    }
    out << QStringLiteral("\n全程警告 %1 条，critical %2 条\n").arg(warnings).arg(criticals);
    if (!bad.isEmpty())
    {
        out << QStringLiteral("QML 错误类警告样本：\n");
        for (const QString& line : std::as_const(bad))
        {
            out << "  " << line << "\n";
        }
    }
    out << QStringLiteral("\n结论：") << (_failures.isEmpty() ? QStringLiteral("PASS") : QStringLiteral("FAIL")) << "\n";
    for (const QString& failure : std::as_const(_failures))
    {
        out << "  - " << failure << "\n";
    }
    out.flush();
    summaryFile.close();
    _metricsFile.close();

    if (_failures.isEmpty())
    {
        std::fprintf(stderr, "STRESS PASS (%s)\n", qPrintable(QDir::toNativeSeparators(_outDir)));
    }
    else
    {
        std::fprintf(stderr, "STRESS FAIL: %s (%s)\n", qPrintable(_failures.join(QStringLiteral("; "))),
                     qPrintable(QDir::toNativeSeparators(_outDir)));
    }
    std::fflush(stderr);
    QCoreApplication::exit(_failures.isEmpty() ? 0 : 1);
}

/*****************************************************
函数名称：void StressRunner::injectTextLine(bool received)
入口参数：received为真时作为接收数据，否则作为发送数据
出口参数：无
函数功能：注入一条 32~256 字节的可打印 ASCII 文本行（以 \r\n 结尾）
*****************************************************/
void StressRunner::injectTextLine(bool received)
{
    const int length = randomBetween(32, 256);
    QByteArray line(length + 2, Qt::Uninitialized);
    for (int index = 0; index < length; ++index)
    {
        line[index] = static_cast<char>(randomBetween(0x20, 0x7E));
    }
    line[length] = '\r';
    line[length + 1] = '\n';

    if (received)
    {
        _traffic->appendReceived(line);
        _recentText.append(line.left(length));
        if (_recentText.size() > 4096)
        {
            _recentText.remove(0, _recentText.size() - 4096);
        }
    }
    else
    {
        _traffic->appendSent(line);
    }
    _current.injectedBytes += static_cast<quint64>(line.size());
}

/*****************************************************
函数名称：void StressRunner::injectFloodChunk()
入口参数：无
出口参数：无
函数功能：注入 4 KB 随机二进制接收数据
*****************************************************/
void StressRunner::injectFloodChunk()
{
    QByteArray chunk(4096, Qt::Uninitialized);
    _random.fillRange(reinterpret_cast<quint32*>(chunk.data()), chunk.size() / 4);
    _traffic->appendReceived(chunk);
    _current.injectedBytes += static_cast<quint64>(chunk.size());
}

/*****************************************************
函数名称：void StressRunner::injectRtcm()
入口参数：无
出口参数：无
函数功能：生成一帧 RTCM3（2% 坏 CRC，1% 前置垃圾字节），按随机 1~600 字节切块
          同时送入 RTCM 解析与收发记录
*****************************************************/
void StressRunner::injectRtcm()
{
    if (_random.bounded(100) == 0)
    {
        QByteArray garbage(randomBetween(1, 50), Qt::Uninitialized);
        for (char& value : garbage)
        {
            value = static_cast<char>(_random.bounded(256));
        }
        _rtcmPending.append(garbage);
    }

    const int length = randomBetween(20, 300);
    const int message = kRtcmMessages[_random.bounded(static_cast<int>(std::size(kRtcmMessages)))];
    QByteArray frame;
    frame.reserve(length + 6);
    frame.append(static_cast<char>(0xD3));
    frame.append(static_cast<char>((length >> 8) & 0x03));
    frame.append(static_cast<char>(length & 0xFF));
    QByteArray payload(length, Qt::Uninitialized);
    for (char& value : payload)
    {
        value = static_cast<char>(_random.bounded(256));
    }
    payload[0] = static_cast<char>((message >> 4) & 0xFF);
    payload[1] = static_cast<char>(((message & 0x0F) << 4) | (payload[1] & 0x0F));
    frame.append(payload);
    quint32 crc = Rtcm3Parser::crc24q(frame);
    if (_random.bounded(50) == 0)
    {
        crc ^= 0x000001;
    }
    frame.append(static_cast<char>((crc >> 16) & 0xFF));
    frame.append(static_cast<char>((crc >> 8) & 0xFF));
    frame.append(static_cast<char>(crc & 0xFF));
    _rtcmPending.append(frame);

    while (!_rtcmPending.isEmpty())
    {
        const int size = std::min<int>(randomBetween(1, 600), static_cast<int>(_rtcmPending.size()));
        // 剩余数据不足一块时一半概率留到下一帧一起发，模拟跨帧切块。
        if (size == _rtcmPending.size() && _random.bounded(2) == 0)
        {
            break;
        }
        const QByteArray chunk = _rtcmPending.left(size);
        _rtcmPending.remove(0, size);
        _rtcm->appendRawData(chunk);
        _traffic->appendReceived(chunk);
        _current.injectedBytes += static_cast<quint64>(chunk.size());
    }
}

/*****************************************************
函数名称：void StressRunner::mutateProtocol()
入口参数：无
出口参数：无
函数功能：随机增删协议配置与字段、修改字段 hex/长度/颜色，配置数超过 5 时删除当前配置
*****************************************************/
void StressRunner::mutateProtocol()
{
    if (_protocol->configNames().isEmpty())
    {
        _protocol->addConfig();
    }
    if (_protocol->activeIndex() < 0)
    {
        _protocol->setActiveIndex(0);
    }
    if (_protocol->configNames().size() > 5)
    {
        _protocol->removeActiveConfig();
        return;
    }

    const int fieldCount = static_cast<int>(_protocol->fields().size());
    const int field = fieldCount > 0 ? _random.bounded(fieldCount) : -1;
    switch (_random.bounded(6))
    {
    case 0:
        _protocol->addConfig();
        break;
    case 1:
        _protocol->addField();
        break;
    case 2:
        if (field >= 0)
        {
            QStringList bytes;
            const int count = randomBetween(1, 8);
            for (int index = 0; index < count; ++index)
            {
                bytes << QStringLiteral("%1").arg(_random.bounded(256), 2, 16, QLatin1Char('0')).toUpper();
            }
            _protocol->setFieldHex(field, bytes.join(QLatin1Char(' ')));
        }
        break;
    case 3:
        if (field >= 0)
        {
            _protocol->setFieldLength(field, randomBetween(1, 8));
        }
        break;
    case 4:
        if (field >= 0)
        {
            _protocol->setFieldColor(field, QColor::fromHsv(_random.bounded(360), 160, 220));
        }
        break;
    default:
        if (field >= 0)
        {
            _protocol->removeField(field);
        }
        break;
    }
}

/*****************************************************
函数名称：void StressRunner::churnUi(int action)
入口参数：action为操作类型：0 切页，1 切主题，2 改面板布局，3 发提示，4 轮换提示位置
出口参数：无
函数功能：执行一项界面操作
*****************************************************/
void StressRunner::churnUi(int action)
{
    QObject* root = rootObject();
    switch (action)
    {
    case 0:
        if (root != nullptr)
        {
            QMetaObject::invokeMethod(root, "navigateTo", Q_ARG(QVariant, QVariant(_random.bounded(4))),
                                      Q_ARG(QVariant, QVariant(true)));
        }
        break;
    case 1:
        if (QObject* theme = singleton("SystemTheme"))
        {
            QMetaObject::invokeMethod(theme, "toggleTheme");
        }
        break;
    case 2:
        if (QObject* layout = layoutObject())
        {
            layout->setProperty("sidePanelRight", _random.bounded(2) == 0);
            layout->setProperty("sidePanelCollapsed", _random.bounded(4) == 0);
            layout->setProperty("sidePanelPage", _random.bounded(4));
        }
        break;
    case 3:
        QMetaObject::invokeMethod(_connection, "notify", Q_ARG(QString, QStringLiteral("info")),
                                  Q_ARG(QString, QStringLiteral("压力测试")),
                                  Q_ARG(QString, QStringLiteral("第 %1 条提示").arg(++_uiCounter)));
        break;
    default:
        if (QObject* settings = singleton("UiSettings"))
        {
            settings->setProperty("infoBarPosition", (settings->property("infoBarPosition").toInt() + 1) % 4);
        }
        break;
    }
}

/*****************************************************
函数名称：void StressRunner::restoreUi()
入口参数：无
出口参数：无
函数功能：恢复界面默认状态：浅色主题、第一页、面板在底部且展开、提示在左上
*****************************************************/
void StressRunner::restoreUi()
{
    if (QObject* theme = singleton("SystemTheme"))
    {
        theme->setProperty("theme", 0);
    }
    if (QObject* root = rootObject())
    {
        QMetaObject::invokeMethod(root, "navigateTo", Q_ARG(QVariant, QVariant(0)), Q_ARG(QVariant, QVariant(false)));
    }
    if (QObject* layout = layoutObject())
    {
        layout->setProperty("sidePanelRight", false);
        layout->setProperty("sidePanelCollapsed", false);
    }
    if (QObject* settings = singleton("UiSettings"))
    {
        settings->setProperty("infoBarPosition", 0);
    }
}

/*****************************************************
函数名称：QObject* StressRunner::rootObject() const
入口参数：无
出口参数：根窗口对象，未加载时为空
函数功能：返回 QML 根窗口
*****************************************************/
QObject* StressRunner::rootObject() const
{
    const QList<QObject*> roots = _engine->rootObjects();
    return roots.isEmpty() ? nullptr : roots.first();
}

/*****************************************************
函数名称：QObject* StressRunner::singleton(const char* typeName) const
入口参数：typeName为单例类型名
出口参数：单例对象，取不到时为空
函数功能：返回 QML 模块 App 中的单例
*****************************************************/
QObject* StressRunner::singleton(const char* typeName) const
{
    return _engine->singletonInstance<QObject*>("App", typeName);
}

/*****************************************************
函数名称：QObject* StressRunner::layoutObject() const
入口参数：无
出口参数：串口监视页的布局设置对象，找不到时为空
函数功能：按 objectName "monitorLayout" 查找布局设置
*****************************************************/
QObject* StressRunner::layoutObject() const
{
    QObject* root = rootObject();
    return root != nullptr ? root->findChild<QObject*>(QStringLiteral("monitorLayout")) : nullptr;
}

/*****************************************************
函数名称：int StressRunner::randomBetween(int low, int high)
入口参数：low、high为闭区间端点
出口参数：区间内的随机整数
函数功能：返回 [low, high] 内的随机整数
*****************************************************/
int StressRunner::randomBetween(int low, int high)
{
    return low + static_cast<int>(_random.bounded(high - low + 1));
}

/*****************************************************
函数名称：void StressRunner::onMetricsTick()
入口参数：无
出口参数：无
函数功能：每秒采样资源，更新阶段峰值并追加一行 metrics.csv
*****************************************************/
void StressRunner::onMetricsTick()
{
    const ResourceSample sample = sampleProcess();
    const qint64 nowMs = _clock.elapsed();
    double cpuPercent = 0.0;
    if (_lastCpuMs >= 0 && nowMs > _lastCpuMs)
    {
        const double cpuMs = (sample.cpu100ns - _lastCpu100ns) / 10000.0;
        cpuPercent = cpuMs / static_cast<double>(nowMs - _lastCpuMs) / std::max(1, QThread::idealThreadCount()) * 100.0;
    }
    _lastCpuMs = nowMs;
    _lastCpu100ns = sample.cpu100ns;

    const QString phase = _current.name.isEmpty() ? QStringLiteral("idle") : _current.name;
    if (!_current.name.isEmpty())
    {
        _current.peakPrivateMb = std::max(_current.peakPrivateMb, sample.privateMb);
        _current.peakWorkingSetMb = std::max(_current.peakWorkingSetMb, sample.workingSetMb);
        if (_current.name == QStringLiteral("soak"))
        {
            _soakMemory.append({(nowMs - _phaseStartMs) / 1000.0, sample.privateMb});
        }
    }

    const QString line = QStringLiteral("%1,%2,%3,%4,%5,%6,%7,%8,%9,%10\n")
                             .arg(nowMs / 1000.0, 0, 'f', 1)
                             .arg(phase)
                             .arg(sample.workingSetMb, 0, 'f', 1)
                             .arg(sample.privateMb, 0, 'f', 1)
                             .arg(sample.handles)
                             .arg(sample.gdiObjects)
                             .arg(sample.userObjects)
                             .arg(cpuPercent, 0, 'f', 1)
                             .arg(_windowMaxLagMs)
                             .arg(_current.injectedBytes);
    _metricsFile.write(line.toUtf8());
    _metricsFile.flush();
    _windowMaxLagMs = 0;
}

/*****************************************************
函数名称：void StressRunner::onLagProbe()
入口参数：无
出口参数：无
函数功能：10 毫秒探测定时器，记录相对期望时刻的迟到
*****************************************************/
void StressRunner::onLagProbe()
{
    const qint64 nowMs = _clock.elapsed();
    const qint64 lag = std::max<qint64>(0, nowMs - _lastProbeMs - 10);
    _lastProbeMs = nowMs;
    _windowMaxLagMs = std::max(_windowMaxLagMs, lag);
    if (!_current.name.isEmpty())
    {
        _lagSamples.append(lag);
    }
}

/*****************************************************
函数名称：void StressRunner::messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message)
入口参数：type为消息类型，context为来源，message为消息文本
出口参数：无
函数功能：把 Qt 消息写入 messages.log，统计警告/critical 与 QML 错误类警告，再交给原处理器
*****************************************************/
void StressRunner::messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    {
        QMutexLocker locker(&gMessageMutex);
        static const char* const names[] = {"debug", "warning", "critical", "fatal", "info"};
        const QString line = QStringLiteral("%1 [%2] %3\n")
                                 .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                      QLatin1String(names[std::clamp(static_cast<int>(type), 0, 4)]), message);
        if (gMessageFile != nullptr)
        {
            gMessageFile->write(line.toUtf8());
            gMessageFile->flush();
        }
        // 二进制数据按 UTF-8 显示时字体回退产生的提示不计入警告（只写日志）。
        const bool fontFallback = message.contains(QStringLiteral("OpenType support missing")) ||
                                  message.contains(QStringLiteral("CreateFontFaceFromHDC"));
        if (type == QtWarningMsg && !fontFallback)
        {
            ++gWarnings;
            static const QStringList badMarks = {QStringLiteral("TypeError"), QStringLiteral("ReferenceError"),
                                                 QStringLiteral("Binding loop"), QStringLiteral(".qml:")};
            for (const QString& mark : badMarks)
            {
                if (message.contains(mark))
                {
                    if (gBadMessages.size() < 20)
                    {
                        gBadMessages << message;
                    }
                    break;
                }
            }
        }
        else if (type == QtCriticalMsg || type == QtFatalMsg)
        {
            ++gCriticals;
        }
    }
    if (gPreviousHandler != nullptr)
    {
        gPreviousHandler(type, context, message);
    }
}
