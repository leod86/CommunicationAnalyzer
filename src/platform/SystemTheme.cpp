#include "platform/SystemTheme.h"

#include <QEvent>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPalette>
#include <QSettings>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace
{
// 设置键：主题模式。
constexpr auto kThemeModeKey = "appearance/themeMode";
// 默认强调色，系统未提供强调色时使用。
constexpr auto kDefaultAccentColor = "#0078D4";
// 设置键：Mica 背景开关。
constexpr auto kMicaKey = "appearance/mica";

// 读取系统内部版本号，DWMWA_SYSTEMBACKDROP_TYPE 需要 22621 及以上。
bool isMicaSupported()
{
#ifdef Q_OS_WIN
    using RtlGetVersionPointer = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    const HMODULE module = GetModuleHandleW(L"ntdll.dll");
    if (module == nullptr)
    {
        return false;
    }
    const auto rtlGetVersion = reinterpret_cast<RtlGetVersionPointer>(
        reinterpret_cast<void*>(GetProcAddress(module, "RtlGetVersion")));
    RTL_OSVERSIONINFOW versionInfo{};
    versionInfo.dwOSVersionInfoSize = sizeof(versionInfo);
    if (rtlGetVersion == nullptr || rtlGetVersion(&versionInfo) != 0)
    {
        return false;
    }
    return versionInfo.dwBuildNumber >= 22621;
#else
    return false;
#endif
}
}

/*****************************************************
函数名称：SystemTheme::SystemTheme(QObject* parent)
入口参数：parent为父对象
出口参数：无
函数功能：读取主题设置并初始化系统配色与图标字体
*****************************************************/
SystemTheme::SystemTheme(QObject* parent)
    : QObject(parent)
{
    QSettings settings;
    const int savedMode = settings.value(QString::fromLatin1(kThemeModeKey), FollowSystem).toInt();
    _mode = (savedMode == Light || savedMode == Dark) ? savedMode : static_cast<int>(FollowSystem);
    _micaSupported = isMicaSupported();
    _micaEnabled = settings.value(QString::fromLatin1(kMicaKey), true).toBool();

    // 选择可用图标字体，Windows 11 用 Fluent，Windows 10 退化为 MDL2。
    const QStringList families = QFontDatabase::families();
    _iconFont = families.contains(QStringLiteral("Segoe Fluent Icons"))
                    ? QStringLiteral("Segoe Fluent Icons")
                    : QStringLiteral("Segoe MDL2 Assets");

    applySystemPalette();

    // 系统配色变化时刷新生效深色与强调色。
    if (QGuiApplication::instance() != nullptr)
    {
        QGuiApplication::instance()->installEventFilter(this);
    }
}

/*****************************************************
函数名称：SystemTheme::~SystemTheme()
入口参数：无
出口参数：无
函数功能：释放主题对象前移除应用级事件过滤器
*****************************************************/
SystemTheme::~SystemTheme()
{
    if (QGuiApplication::instance() != nullptr)
    {
        QGuiApplication::instance()->removeEventFilter(this);
    }
}

/*****************************************************
函数名称：bool SystemTheme::eventFilter(QObject* watched, QEvent* event)
入口参数：watched为事件发送对象，event为事件
出口参数：是否吞掉该事件
函数功能：捕获应用配色变化事件并刷新系统配色
*****************************************************/
bool SystemTheme::eventFilter(QObject* watched, QEvent* event)
{
    // 系统调色板变化时重新读取深色状态与强调色。
    if (event != nullptr && event->type() == QEvent::ApplicationPaletteChange)
    {
        applySystemPalette();
    }
    return QObject::eventFilter(watched, event);
}

/*****************************************************
函数名称：int SystemTheme::mode() const
入口参数：无
出口参数：主题模式
函数功能：返回当前主题模式
*****************************************************/
int SystemTheme::mode() const
{
    return _mode;
}

/*****************************************************
函数名称：void SystemTheme::setMode(int mode)
入口参数：mode为主题模式
出口参数：无
函数功能：设置主题模式并写入用户设置
*****************************************************/
void SystemTheme::setMode(int mode)
{
    const int normalizedMode = (mode == Light || mode == Dark) ? mode : static_cast<int>(FollowSystem);
    if (normalizedMode == _mode)
    {
        return;
    }

    _mode = normalizedMode;
    QSettings settings;
    settings.setValue(QString::fromLatin1(kThemeModeKey), _mode);
    emit modeChanged();
    emit darkChanged();
}

/*****************************************************
函数名称：bool SystemTheme::isDark() const
入口参数：无
出口参数：是否生效深色
函数功能：按主题模式返回当前是否生效深色
*****************************************************/
bool SystemTheme::isDark() const
{
    // 显式指定深浅色时忽略系统配色，否则跟随系统。
    if (_mode == Light)
    {
        return false;
    }
    if (_mode == Dark)
    {
        return true;
    }
    return _systemDark;
}

/*****************************************************
函数名称：QColor SystemTheme::accent() const
入口参数：无
出口参数：系统强调色
函数功能：返回系统强调色
*****************************************************/
QColor SystemTheme::accent() const
{
    return _accent;
}

/*****************************************************
函数名称：QString SystemTheme::iconFont() const
入口参数：无
出口参数：图标字体族名
函数功能：返回图标字体族名
*****************************************************/
QString SystemTheme::iconFont() const
{
    return _iconFont;
}

/*****************************************************
函数名称：bool SystemTheme::micaSupported() const
入口参数：无
出口参数：系统是否支持 Mica
函数功能：返回系统是否支持 Mica 背景
*****************************************************/
bool SystemTheme::micaSupported() const
{
    return _micaSupported;
}

/*****************************************************
函数名称：bool SystemTheme::micaEnabled() const
入口参数：无
出口参数：用户是否开启 Mica
函数功能：返回用户是否开启 Mica 背景
*****************************************************/
bool SystemTheme::micaEnabled() const
{
    return _micaEnabled;
}

/*****************************************************
函数名称：void SystemTheme::setMicaEnabled(bool enabled)
入口参数：enabled为是否开启 Mica
出口参数：无
函数功能：设置 Mica 背景开关并写入用户设置
*****************************************************/
void SystemTheme::setMicaEnabled(bool enabled)
{
    if (_micaEnabled == enabled)
    {
        return;
    }
    _micaEnabled = enabled;
    QSettings settings;
    settings.setValue(QString::fromLatin1(kMicaKey), _micaEnabled);
    emit micaChanged();
}

/*****************************************************
函数名称：bool SystemTheme::mica() const
入口参数：无
出口参数：当前是否生效 Mica
函数功能：系统支持且用户开启时返回真
*****************************************************/
bool SystemTheme::mica() const
{
    return _micaSupported && _micaEnabled;
}

/*****************************************************
函数名称：void SystemTheme::applySystemPalette()
入口参数：无
出口参数：无
函数功能：从系统调色板重新计算生效深色并广播变化
*****************************************************/
void SystemTheme::applySystemPalette()
{
    const QPalette palette = QGuiApplication::palette();
    const bool systemDark = palette.color(QPalette::Window).lightness() < 128;

    QColor accentColor = palette.color(QPalette::Accent);
    if (!accentColor.isValid())
    {
        accentColor = QColor(QString::fromLatin1(kDefaultAccentColor));
    }

    const bool darkBefore = isDark();
    const bool accentBefore = _accent != accentColor;

    _systemDark = systemDark;
    _accent = accentColor;

    if (accentBefore)
    {
        emit accentChanged();
    }
    if (darkBefore != isDark())
    {
        emit darkChanged();
    }
}
