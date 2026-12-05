#ifndef UPDATEMANAGER_H
#define UPDATEMANAGER_H

#include <QObject>
#include <QFile>
#include <QJsonArray>
#include <QNetworkRequest>
#include <QPointer>
#include <QQmlEngine>
#include <QUrl>
#include <QVersionNumber>
#include <qqmlintegration.h>

class QJSEngine;
class QNetworkAccessManager;
class QNetworkReply;

/*****************************************************
类名称：UpdateManager
类功能：仅在 MSI 安装目录内检查 GitHub 正式版并执行升级；
        确认、下载进度与失败提示由 QML 按本单例的属性与信号显示
*****************************************************/
class UpdateManager final : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Updater)
    QML_SINGLETON

    // 是否显示"发现新版本"确认框。
    Q_PROPERTY(bool confirmVisible READ confirmVisible NOTIFY confirmChanged FINAL)
    // 确认框正文（当前版本与最新版本）。
    Q_PROPERTY(QString confirmText READ confirmText NOTIFY confirmChanged FINAL)
    // 是否显示下载进度框。
    Q_PROPERTY(bool progressVisible READ progressVisible NOTIFY progressChanged FINAL)
    // 下载进度百分比，-1 表示进度未知（不确定进度条）。
    Q_PROPERTY(int progressValue READ progressValue NOTIFY progressChanged FINAL)
    // 下载进度提示文字。
    Q_PROPERTY(QString progressText READ progressText NOTIFY progressChanged FINAL)
    // 是否正在检查更新。
    Q_PROPERTY(bool checking READ checking NOTIFY checkingChanged FINAL)

public:
    // 返回 QML 单例使用的唯一实例。
    static UpdateManager* create(QQmlEngine* engine, QJSEngine* scriptEngine);

    // 创建应用程序更新管理器。
    // 构造函数不提供默认参数：有默认构造时 QML 会绕过 create() 另建实例，导致界面与后端不是同一对象。
    explicit UpdateManager(QObject* parent);
    // 释放更新管理器和未完成的下载文件。
    ~UpdateManager() override;

    // 在程序启动后异步检查并安装新版本。
    void checkForUpdates();

    // 返回是否显示确认框。
    bool confirmVisible() const;
    // 返回确认框正文。
    QString confirmText() const;
    // 返回是否显示下载进度框。
    bool progressVisible() const;
    // 返回下载进度百分比。
    int progressValue() const;
    // 返回下载进度提示文字。
    QString progressText() const;
    // 返回是否正在检查更新。
    bool checking() const;

    // 手动检查更新：忽略已跳过的版本，结束后以提示告知结果。
    Q_INVOKABLE void checkManually();

    // 确认框：立即更新。
    Q_INVOKABLE void acceptUpdate();
    // 确认框：跳过此版本。
    Q_INVOKABLE void skipVersion();
    // 确认框：稍后提醒。
    Q_INVOKABLE void remindLater();
    // 中止当前安装包下载并清理临时文件。
    Q_INVOKABLE void cancelDownload();

signals:
    // 确认框状态变化信号。
    void confirmChanged();
    // 下载进度状态变化信号。
    void progressChanged();
    // 更新失败信号，界面以对话框显示 title 与 text。
    void errorOccurred(const QString& title, const QString& text);
    // 检查状态变化信号。
    void checkingChanged();
    // 手动检查结果提示，kind 为 info/success/warning/error，界面以信息栏显示。
    void notice(const QString& kind, const QString& title, const QString& text);

private:
    // 结束一次检查：found 表示已弹出新版本确认框，failure 非空表示检查失败；手动检查时发出结果提示。
    void finishCheck(bool found, const QString& failure);
    // 创建访问 GitHub API 或发布资源的网络请求。
    QNetworkRequest createRequest(const QUrl& url) const;
    // 获取 R2 镜像上的 latest.json 更新清单。
    void requestMirrorManifest();
    // 返回镜像清单 latest.json 的完整地址。
    QUrl mirrorManifestUrl() const;
    // 处理镜像清单响应，失败时回退到 GitHub Release API。
    void handleMirrorManifestReply(QNetworkReply* reply);
    // 获取最新正式 Release 的元数据。
    void requestLatestRelease();
    // 应用已确认的新版本信息并弹出更新确认框，版本不新或已跳过时返回 false。
    bool applyAvailableRelease(const QVersionNumber& version, const QUrl& installerUrl,
                               const QUrl& checksumUrl, const QByteArray& expectedChecksum);
    // 从 Release 资源清单中查找指定文件的下载地址。
    QUrl findAssetUrl(const QJsonArray& assets, const QString& assetName) const;
    // 下载安装包 SHA-256 校验文件。
    void requestChecksum(const QUrl& checksumUrl);
    // 下载 MSI 安装包并实时计算校验值。
    void requestInstaller(const QUrl& installerUrl);
    // 开始或续传一次安装包下载请求。
    void startInstallerDownload();
    // 按响应状态码决定追加写入还是从零重写，失败返回 false。
    bool resolveInstallerResponseMode(int httpStatus);
    // 安排一次退避重试，重试次数用尽时返回 false。
    bool scheduleInstallerRetry();
    // 复位断点续传与重试状态，并让待执行的重试失效。
    void resetDownloadRetry();
    // 处理最新 Release 元数据响应。
    void handleLatestReleaseReply(QNetworkReply* reply);
    // 处理 SHA-256 校验文件响应。
    void handleChecksumReply(QNetworkReply* reply);
    // 处理 MSI 下载数据。
    void handleInstallerData(QNetworkReply* reply);
    // 处理 MSI 下载结束事件。
    void handleInstallerFinished(QNetworkReply* reply);
    // 显示新版本确认框，确认后再下载更新。
    void showUpdateConfirmation();
    // 关闭新版本确认框。
    void closeUpdateConfirmation();
    // 显示安装包下载进度框。
    void showDownloadProgress();
    // 按下载字节数刷新进度与提示文字。
    void updateDownloadProgress(qint64 receivedBytes, qint64 totalBytes);
    // 设置下载进度与提示文字并通知界面。
    void setDownloadProgress(int value, const QString& text);
    // 关闭下载进度框。
    void closeDownloadProgress();
    // 显示更新检查、下载或校验失败的原因。
    void showUpdateError(const QString& message);
    // 显示独立安装脚本回传的上次更新失败原因。
    bool showPreviousUpdateFailure();
    // 启动独立更新脚本，等待当前程序退出后安装并重启。
    void installAndRestart();
    // 清理未完成或校验失败的安装包。
    void discardInstaller();
    // 返回随 MSI 一起部署的更新脚本路径。
    QString updateScriptPath() const;
    // 返回独立安装脚本写入更新结果的临时状态文件路径。
    QString updateResultPath() const;

    QNetworkAccessManager* _networkManager{nullptr};
    QPointer<QNetworkReply> _installerReply;
    QFile _installerFile;
    // 下载中的 .part 临时文件路径，校验通过后才重命名为最终安装包。
    QString _installerPartPath;
    // 本次请求的续传起点字节数，响应 200 时会归零。
    qint64 _resumeOffset{0};
    // 已执行的重试次数，最多 kMaxDownloadRetries 次。
    int _downloadRetryCount{0};
    // 重试令牌，取消或重新开始时递增以作废待执行的重试。
    int _retryToken{0};
    // 本次响应是追加写入还是从头写入是否已确定。
    bool _installerWriteModeResolved{false};
    // 写入临时文件是否已失败，失败后不再重试。
    bool _installerWriteFailed{false};
    QVersionNumber _availableVersion;
    QUrl _installerUrl;
    QUrl _checksumUrl;
    QString _downloadedInstallerPath;
    QByteArray _expectedChecksum;
    bool _checkStarted{false};
    bool _checking{false}; // 是否正在检查更新
    bool _manualCheck{false}; // 当前检查是否由用户手动发起
    bool _downloadCancelled{false};
    bool _installationStarted{false};

    // 界面状态。
    QString _confirmText;       // 确认框正文
    QString _progressText;      // 下载进度提示文字
    int _progressValue{-1};     // 下载进度百分比，-1 为不确定
    bool _confirmVisible{false}; // 是否显示确认框
    bool _progressVisible{false}; // 是否显示下载进度框
};

#endif // UPDATEMANAGER_H
