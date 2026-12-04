#include "platform/WindowFrame.h"

#include <QEvent>
#include <QGuiApplication>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#endif

namespace
{
// 缩放区宽度（逻辑像素）。
constexpr qreal kResizeBorder = 6.0;
// DWM 边框扩展边距，用于保留窗口阴影。
constexpr int kDwmFrameMargin = 1;
// DWMWA_SYSTEMBACKDROP_TYPE 属性编号及取值（旧 SDK 未定义）。
constexpr int kDwmSystemBackdropType = 38;
constexpr int kBackdropNone = 1;
// 4 为 Mica Alt（标签页式 Mica），取色比 2 更浓，与 Ela 一致。
constexpr int kBackdropMica = 4;
// DWM 深色标题栏属性编号，Windows 10 早期版本使用 DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1。
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
// 将窗口客户区坐标换算成 Qt 逻辑坐标，用于比较 QQuickItem 区域。
QPointF toLogicalPoint(HWND nativeWindow, const QPoint& clientPoint, qreal devicePixelRatio)
{
#ifdef Q_OS_WIN
    Q_UNUSED(nativeWindow)
#endif
    return QPointF(clientPoint.x() / devicePixelRatio, clientPoint.y() / devicePixelRatio);
}

// 判断逻辑坐标是否落在项的场景区域内。
bool containsPoint(QQuickItem* item, const QPointF& scenePoint)
{
    if (item == nullptr)
    {
        return false;
    }
    const QRectF sceneRect(item->mapToScene(QPointF(0.0, 0.0)), item->size());
    return sceneRect.contains(scenePoint);
}
}

/*****************************************************
函数名称：WindowFrame::WindowFrame(QObject* parent)
入口参数：parent为父对象
出口参数：无
函数功能：创建窗口框架对象并安装原生事件过滤器
*****************************************************/
WindowFrame::WindowFrame(QObject* parent)
    : QObject(parent)
{
    QGuiApplication::instance()->installNativeEventFilter(this);
}

/*****************************************************
函数名称：WindowFrame::~WindowFrame()
入口参数：无
出口参数：无
函数功能：释放窗口框架前移除原生事件过滤器
*****************************************************/
WindowFrame::~WindowFrame()
{
    if (QGuiApplication::instance() != nullptr)
    {
        QGuiApplication::instance()->removeNativeEventFilter(this);
    }
}

/*****************************************************
函数名称：QQuickWindow* WindowFrame::window() const
入口参数：无
出口参数：接管的窗口
函数功能：返回接管的窗口
*****************************************************/
QQuickWindow* WindowFrame::window() const
{
    return _window;
}

/*****************************************************
函数名称：void WindowFrame::setWindow(QQuickWindow* window)
入口参数：window为接管的窗口
出口参数：无
函数功能：切换接管的窗口并应用无边框原生样式
*****************************************************/
void WindowFrame::setWindow(QQuickWindow* window)
{
    if (_window == window)
    {
        return;
    }

    if (_window != nullptr)
    {
        disconnect(_window, nullptr, this, nullptr);
        _window->removeEventFilter(this);
    }

    _window = window;
    emit windowChanged();

    if (_window != nullptr)
    {
        // 原生窗口在首次显示时才创建，此时再应用边框样式；不能主动调用 winId() 提前创建。
        _window->installEventFilter(this);
        applyFrame();
    }
}

/*****************************************************
函数名称：bool WindowFrame::eventFilter(QObject* watched, QEvent* event)
入口参数：watched为事件对象，event为事件
出口参数：是否吞掉该事件
函数功能：窗口显示或原生窗口创建后应用边框样式
*****************************************************/
bool WindowFrame::eventFilter(QObject* watched, QEvent* event)
{
    // 原生窗口在首次显示时才创建，此时再应用边框样式；不能主动调用 winId() 提前创建。
    if (watched == _window && event != nullptr
        && (event->type() == QEvent::Show || event->type() == QEvent::PlatformSurface))
    {
        applyFrame();
    }
    return QObject::eventFilter(watched, event);
}

/*****************************************************
函数名称：bool WindowFrame::dark() const
入口参数：无
出口参数：是否深色边框
函数功能：返回是否使用深色 DWM 边框
*****************************************************/
bool WindowFrame::dark() const
{
    return _dark;
}

/*****************************************************
函数名称：void WindowFrame::setDark(bool dark)
入口参数：dark为是否深色边框
出口参数：无
函数功能：设置深色 DWM 边框并重新应用窗口样式
*****************************************************/
void WindowFrame::setDark(bool dark)
{
    if (_dark == dark)
    {
        return;
    }
    _dark = dark;
    emit darkChanged();
    applyFrame();
}

/*****************************************************
函数名称：bool WindowFrame::mica() const
入口参数：无
出口参数：是否启用 Mica
函数功能：返回是否启用 Mica 背景
*****************************************************/
bool WindowFrame::mica() const
{
    return _mica;
}

/*****************************************************
函数名称：void WindowFrame::setMica(bool mica)
入口参数：mica为是否启用 Mica
出口参数：无
函数功能：设置 Mica 背景并重新应用窗口样式
*****************************************************/
void WindowFrame::setMica(bool mica)
{
    if (_mica == mica)
    {
        return;
    }
    _mica = mica;
    emit micaChanged();
    applyFrame();
}

/*****************************************************
函数名称：QQuickItem* WindowFrame::maximizeButton() const
入口参数：无
出口参数：最大化按钮项
函数功能：返回最大化按钮项
*****************************************************/
QQuickItem* WindowFrame::maximizeButton() const
{
    return _maximizeButton;
}

/*****************************************************
函数名称：void WindowFrame::setMaximizeButton(QQuickItem* item)
入口参数：item为最大化按钮项
出口参数：无
函数功能：设置最大化按钮项
*****************************************************/
void WindowFrame::setMaximizeButton(QQuickItem* item)
{
    if (_maximizeButton == item)
    {
        return;
    }

    _maximizeButton = item;
    emit maximizeButtonChanged();
}

/*****************************************************
函数名称：void WindowFrame::addHandle(QQuickItem* item)
入口参数：item为可拖动区域项
出口参数：无
函数功能：注册标题栏拖动区域
*****************************************************/
void WindowFrame::addHandle(QQuickItem* item)
{
    if (item != nullptr && !_handles.contains(item))
    {
        _handles.append(item);
    }
}

/*****************************************************
函数名称：void WindowFrame::addExclude(QQuickItem* item)
入口参数：item为交互排除区域项
出口参数：无
函数功能：注册需要保留交互的区域
*****************************************************/
void WindowFrame::addExclude(QQuickItem* item)
{
    if (item != nullptr && !_excludes.contains(item))
    {
        _excludes.append(item);
    }
}

/*****************************************************
函数名称：bool WindowFrame::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
入口参数：eventType为事件类型，message为原生消息，result为返回结果
出口参数：是否已处理该消息
函数功能：处理窗口非客户区计算与命中测试
*****************************************************/
bool WindowFrame::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
{
#ifdef Q_OS_WIN
    Q_UNUSED(eventType)
    if (_window == nullptr || message == nullptr)
    {
        return false;
    }

    // 原生窗口尚未创建（CreateWindowEx 过程中）时不能调用 winId()，否则会重入创建流程。
    if (_window->handle() == nullptr)
    {
        return false;
    }
    auto* nativeMessage = static_cast<MSG*>(message);
    const HWND nativeWindow = reinterpret_cast<HWND>(_window->winId());
    if (nativeWindow == nullptr || nativeMessage->hwnd != nativeWindow)
    {
        return false;
    }

    switch (nativeMessage->message)
    {
    case WM_NCCALCSIZE:
    {
        // 最大化时保留系统边框厚度，避免内容被裁切到屏幕外。
        if (nativeMessage->wParam != 0)
        {
            auto* parameters = reinterpret_cast<NCCALCSIZE_PARAMS*>(nativeMessage->lParam);
            if (IsZoomed(nativeWindow))
            {
                const int frameX = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                const int frameY = GetSystemMetrics(SM_CYSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                parameters->rgrc[0].left += frameX;
                parameters->rgrc[0].right -= frameX;
                parameters->rgrc[0].top += frameY;
                parameters->rgrc[0].bottom -= frameY;
            }
        }
        if (result != nullptr)
        {
            *result = 0;
        }
        return true;
    }
    case WM_NCHITTEST:
    {
        // 命中测试：缩放边框、标题栏拖动区、交互排除区与最大化按钮。
        const int screenX = GET_X_LPARAM(nativeMessage->lParam);
        const int screenY = GET_Y_LPARAM(nativeMessage->lParam);
        POINT clientPoint{screenX, screenY};
        if (!ScreenToClient(nativeWindow, &clientPoint))
        {
            return false;
        }

        RECT windowRect{};
        GetWindowRect(nativeWindow, &windowRect);
        // 边框判定按物理像素换算，保证高 DPI 下缩放区宽度一致。
        const int borderX = qRound(kResizeBorder * _window->devicePixelRatio());
        const int borderY = qRound(kResizeBorder * _window->devicePixelRatio());

        if (!IsZoomed(nativeWindow))
        {
            const bool onLeft = screenX - windowRect.left < borderX;
            const bool onRight = windowRect.right - screenX <= borderX;
            const bool onTop = screenY - windowRect.top < borderY;
            const bool onBottom = windowRect.bottom - screenY <= borderY;
            long hitTest = 0;
            if (onTop && onLeft)
            {
                hitTest = HTTOPLEFT;
            }
            else if (onTop && onRight)
            {
                hitTest = HTTOPRIGHT;
            }
            else if (onBottom && onLeft)
            {
                hitTest = HTBOTTOMLEFT;
            }
            else if (onBottom && onRight)
            {
                hitTest = HTBOTTOMRIGHT;
            }
            else if (onLeft)
            {
                hitTest = HTLEFT;
            }
            else if (onRight)
            {
                hitTest = HTRIGHT;
            }
            else if (onTop)
            {
                hitTest = HTTOP;
            }
            else if (onBottom)
            {
                hitTest = HTBOTTOM;
            }

            if (hitTest != 0)
            {
                if (result != nullptr)
                {
                    *result = hitTest;
                }
                return true;
            }
        }

        const QPointF scenePoint = toLogicalPoint(nativeWindow, QPoint(clientPoint.x, clientPoint.y),
                                                  _window->devicePixelRatio());

        // 交互排除区域优先，保证标题栏按钮可点击。
        for (const auto& excluded : _excludes)
        {
            if (containsPoint(excluded.data(), scenePoint))
            {
                if (result != nullptr)
                {
                    *result = HTCLIENT;
                }
                return true;
            }
        }

        for (const auto& handle : _handles)
        {
            if (containsPoint(handle.data(), scenePoint))
            {
                if (result != nullptr)
                {
                    *result = HTCAPTION;
                }
                return true;
            }
        }
        return false;
    }
    default:
        break;
    }
#else
    Q_UNUSED(eventType)
    Q_UNUSED(message)
    Q_UNUSED(result)
#endif
    return false;
}

/*****************************************************
函数名称：void WindowFrame::applyFrame()
入口参数：无
出口参数：无
函数功能：同步无边框样式、窗口阴影、深色边框与 Mica 背景
*****************************************************/
void WindowFrame::applyFrame()
{
#ifdef Q_OS_WIN
    if (_window == nullptr)
    {
        return;
    }

    if (_window->handle() == nullptr)
    {
        return;
    }
    const HWND nativeWindow = reinterpret_cast<HWND>(_window->winId());
    if (nativeWindow == nullptr)
    {
        return;
    }

    // 无边框窗口仍保留系统边框样式，用于阴影、缩放与贴靠动画。
    const LONG_PTR style = GetWindowLongPtrW(nativeWindow, GWL_STYLE);
    // 去掉 WS_SYSMENU：边框扩展到整窗后，DWM 会在标题区重复绘制系统标题按钮。
    const LONG_PTR desiredStyle =
        (style | WS_THICKFRAME | WS_CAPTION | WS_MAXIMIZEBOX | WS_MINIMIZEBOX) & ~static_cast<LONG_PTR>(WS_SYSMENU);
    if (style != desiredStyle)
    {
        SetWindowLongPtrW(nativeWindow, GWL_STYLE, desiredStyle);
        // 样式变化后通知系统重新计算非客户区。
        SetWindowPos(nativeWindow, nullptr, 0, 0, 0, 0,
                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    // Qt 对带透明通道的无边框窗口会开启 DWM 模糊穿透（整窗透明），会盖掉 Mica，这里关闭。
    DWM_BLURBEHIND blurBehind{};
    blurBehind.dwFlags = DWM_BB_ENABLE;
    blurBehind.fEnable = FALSE;
    DwmEnableBlurBehindWindow(nativeWindow, &blurBehind);
    const LONG_PTR exStyle = GetWindowLongPtrW(nativeWindow, GWL_EXSTYLE);
    if ((exStyle & WS_EX_LAYERED) != 0)
    {
        SetWindowLongPtrW(nativeWindow, GWL_EXSTYLE, exStyle & ~WS_EX_LAYERED);
    }

    // Mica 需要整窗扩展边框（-1），否则只扩展 1 像素保留系统阴影。
    const int margin = _mica ? -1 : kDwmFrameMargin;
    const MARGINS margins{margin, margin, margin, margin};
    DwmExtendFrameIntoClientArea(nativeWindow, &margins);

    // 深色边框决定 Mica 的深浅取色。
    const BOOL darkValue = _dark ? TRUE : FALSE;
    DwmSetWindowAttribute(nativeWindow, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkValue, sizeof(darkValue));

    // 系统背景类型：1 无，4 Mica Alt（Windows 11 22H2+，旧系统调用失败无副作用）。
    const int backdropType = _mica ? kBackdropMica : kBackdropNone;
    DwmSetWindowAttribute(nativeWindow, kDwmSystemBackdropType, &backdropType, sizeof(backdropType));
#endif
}
