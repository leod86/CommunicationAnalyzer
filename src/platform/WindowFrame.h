#ifndef APPWINDOWFRAME_H
#define APPWINDOWFRAME_H

#include <QAbstractNativeEventFilter>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <qqmlintegration.h>
#include <QQuickItem>
#include <QQuickWindow>

/*****************************************************
类名称：WindowFrame
类功能：为无边框 QQuickWindow 提供 Windows 原生非客户区、缩放与命中测试
*****************************************************/
class WindowFrame : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
    QML_ELEMENT

    // 需要接管边框与命中测试的窗口。
    Q_PROPERTY(QQuickWindow* window READ window WRITE setWindow NOTIFY windowChanged FINAL)
    // 最大化按钮项（预留给 Win11 贴靠布局 HTMAXBUTTON，当前命中测试未使用）。
    // 是否使用深色 DWM 边框（由 QML 绑定 SystemTheme.dark）。
    Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY darkChanged FINAL)
    // 是否启用 Mica 背景（由 QML 绑定 SystemTheme.mica），启用时窗口底色须为透明。
    Q_PROPERTY(bool mica READ mica WRITE setMica NOTIFY micaChanged FINAL)
    Q_PROPERTY(QQuickItem* maximizeButton READ maximizeButton WRITE setMaximizeButton NOTIFY maximizeButtonChanged FINAL)

public:
    // 创建窗口框架对象。
    explicit WindowFrame(QObject* parent = nullptr);
    // 注销原生事件过滤器。
    ~WindowFrame() override;

    // 返回接管的窗口。
    QQuickWindow* window() const;
    // 设置接管的窗口。
    void setWindow(QQuickWindow* window);
    // 返回/设置深色边框。
    bool dark() const;
    void setDark(bool dark);
    // 返回/设置 Mica 背景。
    bool mica() const;
    void setMica(bool mica);
    // 返回最大化按钮项。
    QQuickItem* maximizeButton() const;
    // 设置最大化按钮项。
    void setMaximizeButton(QQuickItem* item);

    // 注册可拖动窗口的标题栏区域，命中时返回 HTCAPTION。
    Q_INVOKABLE void addHandle(QQuickItem* item);
    // 注册需要保留交互的区域（标题栏按钮等），命中时返回 HTCLIENT。
    Q_INVOKABLE void addExclude(QQuickItem* item);

    // 处理 Windows 原生消息，接管非客户区计算与命中测试。
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

protected:
    // 监听窗口显示事件，原生窗口创建后应用边框样式。
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    // 窗口变化信号。
    void windowChanged();
    // 最大化按钮变化信号。
    void maximizeButtonChanged();
    // 深色边框变化信号。
    void darkChanged();
    // Mica 背景变化信号。
    void micaChanged();

private:
    // 应用无边框原生样式（边框、阴影、深色边框、Mica 背景）。
    void applyFrame();

    bool _dark = false;                   // 是否深色边框
    bool _mica = false;                   // 是否启用 Mica

    QPointer<QQuickWindow> _window;       // 接管的窗口
    QPointer<QQuickItem> _maximizeButton; // 最大化按钮项
    QList<QPointer<QQuickItem>> _handles; // 拖动区域列表
    QList<QPointer<QQuickItem>> _excludes; // 交互排除区域列表
};

#endif // APPWINDOWFRAME_H
