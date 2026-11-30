#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "ElaWindow.h"

class AboutPage;
class MonitorPage;
class RtcmPage;
class SerialController;
class SettingPage;
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
class BleController;
#endif

class MainWindow final : public ElaWindow
{
    Q_OBJECT

public:
    // 创建通讯分析主窗口。
    explicit MainWindow(QWidget* parent = nullptr);
    // 释放通讯分析主窗口。
    ~MainWindow() override;

private:
    // 初始化主窗口外观与导航页面。
    void initializeWindow();
    // 建立页面和串口控制器之间的信号连接。
    void initializeConnections();

    MonitorPage* _monitorPage{nullptr};
    RtcmPage* _rtcmPage{nullptr};
    SettingPage* _settingPage{nullptr};
    AboutPage* _aboutPage{nullptr};
    SerialController* _serialController{nullptr};
#ifdef COMMUNICATION_ANALYZER_HAS_BLE
    BleController* _bleController{nullptr};
#endif
    QString _monitorPageKey;
    QString _rtcmPageKey;
    QString _settingPageKey;
    QString _aboutPageKey;
};

#endif // MAINWINDOW_H
