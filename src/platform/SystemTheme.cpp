#include "platform/SystemTheme.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QScreen>
#include <QSettings>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace
{
// 设置键，与旧版 Ela 界面的设置页一致。
constexpr auto kThemeKey = "appearance/theme";
constexpr auto kWindowDisplayModeKey = "appearance/windowDisplayMode";
constexpr auto kNavigationModeKey = "appearance/navigationMode";
constexpr auto kStackSwitchModeKey = "appearance/stackSwitchMode";
// 随程序打包的图标字体资源路径。
constexpr auto kIconFontPath = ":/qt/qml/App/assets/ElaAwesome.ttf";

// 读取 Windows 内部版本号，失败返回 0。
int readWindowsBuild()
{
#ifdef Q_OS_WIN
    using RtlGetVersionPointer = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    const HMODULE module = GetModuleHandleW(L"ntdll.dll");
    if (module == nullptr)
    {
        return 0;
    }
    const auto rtlGetVersion = reinterpret_cast<RtlGetVersionPointer>(
        reinterpret_cast<void*>(GetProcAddress(module, "RtlGetVersion")));
    RTL_OSVERSIONINFOW versionInfo{};
    versionInfo.dwOSVersionInfoSize = sizeof(versionInfo);
    if (rtlGetVersion == nullptr || rtlGetVersion(&versionInfo) != 0)
    {
        return 0;
    }
    return static_cast<int>(versionInfo.dwBuildNumber);
#else
    return 0;
#endif
}

// 读取 Windows 强调色：优先取 Explorer\Accent 的 AccentPalette（8 个 RGBA，依次为 Light3、Light2、Light1、
// Accent、Dark1、Dark2、Dark3 与保留色），浅色主题用 Dark1、深色主题用 Light2；没有调色板时用 DWM 的 AccentColor
// （ABGR）推算。读取失败返回 false。
bool readSystemAccent(QColor& lightThemeColor, QColor& darkThemeColor)
{
#ifdef Q_OS_WIN
    BYTE palette[32]{};
    DWORD size = sizeof(palette);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                     L"AccentPalette", RRF_RT_REG_BINARY, nullptr, palette, &size) == ERROR_SUCCESS
        && size >= 28)
    {
        const auto colorAt = [&palette](int index) {
            return QColor(palette[index * 4], palette[index * 4 + 1], palette[index * 4 + 2]);
        };
        lightThemeColor = colorAt(4);
        darkThemeColor = colorAt(1);
        return true;
    }

    DWORD accent = 0;
    size = sizeof(accent);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"AccentColor",
                     RRF_RT_REG_DWORD, nullptr, &accent, &size) == ERROR_SUCCESS)
    {
        const QColor base(static_cast<int>(accent & 0xFF), static_cast<int>((accent >> 8) & 0xFF),
                          static_cast<int>((accent >> 16) & 0xFF));
        lightThemeColor = base.darker(115);
        darkThemeColor = base.lighter(150);
        return true;
    }
#else
    Q_UNUSED(lightThemeColor);
    Q_UNUSED(darkThemeColor);
#endif
    return false;
}

// 把设置值限制在合法范围内，越界时取默认值。
int boundedValue(const QSettings& settings, const char* key, int defaultValue, int maximum)
{
    const int value = settings.value(QString::fromLatin1(key), defaultValue).toInt();
    return (value >= 0 && value <= maximum) ? value : defaultValue;
}
}

/*****************************************************
函数名称：SystemTheme::SystemTheme(QObject* parent)
入口参数：parent为父对象
出口参数：无
函数功能：读取外观设置并加载随程序打包的图标字体
*****************************************************/
SystemTheme::SystemTheme(QObject* parent)
    : QObject(parent)
{
    QSettings settings;
    _theme = boundedValue(settings, kThemeKey, 0, 1);
    _windowDisplayMode = boundedValue(settings, kWindowDisplayModeKey, 0, 5);
    _navigationMode = boundedValue(settings, kNavigationModeKey, 0, 3);
    _stackSwitchMode = boundedValue(settings, kStackSwitchModeKey, 1, 4);
    _windowsBuild = readWindowsBuild();

    // 加载图标字体，失败时退回系统图标字体名（图标显示为方块，但不影响功能）。
    const int fontId = QFontDatabase::addApplicationFont(QString::fromLatin1(kIconFontPath));
    const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
    _iconFont = families.isEmpty() ? QStringLiteral("ElaAwesome") : families.first();

    // 读取系统强调色；用户在系统设置中改色后切回本程序时重新读取。
    readSystemAccent(_systemAccentLight, _systemAccentDark);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive)
        {
            refreshSystemAccent();
        }
    });
}

/*****************************************************
函数名称：bool SystemTheme::systemAccentAvailable() const
入口参数：无
出口参数：是否读到了 Windows 强调色
函数功能：返回系统强调色是否可用
*****************************************************/
bool SystemTheme::systemAccentAvailable() const
{
    return _systemAccentLight.isValid();
}

/*****************************************************
函数名称：QColor SystemTheme::systemAccentLight() const
入口参数：无
出口参数：浅色主题下的系统强调色
函数功能：返回浅色主题下使用的系统强调色
*****************************************************/
QColor SystemTheme::systemAccentLight() const
{
    return _systemAccentLight;
}

/*****************************************************
函数名称：QColor SystemTheme::systemAccentDark() const
入口参数：无
出口参数：深色主题下的系统强调色
函数功能：返回深色主题下使用的系统强调色
*****************************************************/
QColor SystemTheme::systemAccentDark() const
{
    return _systemAccentDark;
}

/*****************************************************
函数名称：void SystemTheme::refreshSystemAccent()
入口参数：无
出口参数：无
函数功能：重新读取 Windows 强调色，变化时通知界面
*****************************************************/
void SystemTheme::refreshSystemAccent()
{
    QColor lightThemeColor;
    QColor darkThemeColor;
    readSystemAccent(lightThemeColor, darkThemeColor);
    if (lightThemeColor == _systemAccentLight && darkThemeColor == _systemAccentDark)
    {
        return;
    }
    _systemAccentLight = lightThemeColor;
    _systemAccentDark = darkThemeColor;
    emit systemAccentChanged();
}

/*****************************************************
函数名称：SystemTheme::~SystemTheme()
入口参数：无
出口参数：无
函数功能：释放主题对象
*****************************************************/
SystemTheme::~SystemTheme() = default;

/*****************************************************
函数名称：void SystemTheme::saveValue(const char* key, int value)
入口参数：key为设置键，value为设置值
出口参数：无
函数功能：写入一个外观设置
*****************************************************/
void SystemTheme::saveValue(const char* key, int value)
{
    QSettings settings;
    settings.setValue(QString::fromLatin1(key), value);
}

/*****************************************************
函数名称：int SystemTheme::theme() const
入口参数：无
出口参数：主题，0 浅色，1 深色
函数功能：返回当前主题
*****************************************************/
int SystemTheme::theme() const
{
    return _theme;
}

/*****************************************************
函数名称：void SystemTheme::setTheme(int theme)
入口参数：theme为主题，0 浅色，1 深色
出口参数：无
函数功能：设置主题并写入用户设置
*****************************************************/
void SystemTheme::setTheme(int theme)
{
    const int normalized = theme == 1 ? 1 : 0;
    if (normalized == _theme)
    {
        return;
    }
    _theme = normalized;
    saveValue(kThemeKey, _theme);
    emit themeChanged();
}

/*****************************************************
函数名称：bool SystemTheme::isDark() const
入口参数：无
出口参数：是否为深色
函数功能：返回当前是否为深色主题
*****************************************************/
bool SystemTheme::isDark() const
{
    return _theme == 1;
}

/*****************************************************
函数名称：void SystemTheme::toggleTheme()
入口参数：无
出口参数：无
函数功能：在浅色与深色之间切换
*****************************************************/
void SystemTheme::toggleTheme()
{
    setTheme(_theme == 1 ? 0 : 1);
}

/*****************************************************
函数名称：int SystemTheme::windowDisplayMode() const
入口参数：无
出口参数：窗口效果
函数功能：返回窗口效果
*****************************************************/
int SystemTheme::windowDisplayMode() const
{
    return _windowDisplayMode;
}

/*****************************************************
函数名称：void SystemTheme::setWindowDisplayMode(int mode)
入口参数：mode为窗口效果，0~5
出口参数：无
函数功能：设置窗口效果并写入用户设置
*****************************************************/
void SystemTheme::setWindowDisplayMode(int mode)
{
    if (mode < 0 || mode > 5 || mode == _windowDisplayMode)
    {
        return;
    }
    _windowDisplayMode = mode;
    saveValue(kWindowDisplayModeKey, _windowDisplayMode);
    emit windowDisplayModeChanged();
}

/*****************************************************
函数名称：int SystemTheme::navigationMode() const
入口参数：无
出口参数：导航栏模式
函数功能：返回导航栏模式
*****************************************************/
int SystemTheme::navigationMode() const
{
    return _navigationMode;
}

/*****************************************************
函数名称：void SystemTheme::setNavigationMode(int mode)
入口参数：mode为导航栏模式，0~3
出口参数：无
函数功能：设置导航栏模式并写入用户设置
*****************************************************/
void SystemTheme::setNavigationMode(int mode)
{
    if (mode < 0 || mode > 3 || mode == _navigationMode)
    {
        return;
    }
    _navigationMode = mode;
    saveValue(kNavigationModeKey, _navigationMode);
    emit navigationModeChanged();
}

/*****************************************************
函数名称：int SystemTheme::stackSwitchMode() const
入口参数：无
出口参数：页面切换动画
函数功能：返回页面切换动画
*****************************************************/
int SystemTheme::stackSwitchMode() const
{
    return _stackSwitchMode;
}

/*****************************************************
函数名称：void SystemTheme::setStackSwitchMode(int mode)
入口参数：mode为页面切换动画，0~4
出口参数：无
函数功能：设置页面切换动画并写入用户设置
*****************************************************/
void SystemTheme::setStackSwitchMode(int mode)
{
    if (mode < 0 || mode > 4 || mode == _stackSwitchMode)
    {
        return;
    }
    _stackSwitchMode = mode;
    saveValue(kStackSwitchModeKey, _stackSwitchMode);
    emit stackSwitchModeChanged();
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
函数名称：int SystemTheme::windowsBuild() const
入口参数：无
出口参数：Windows 内部版本号
函数功能：返回 Windows 内部版本号
*****************************************************/
int SystemTheme::windowsBuild() const
{
    return _windowsBuild;
}

/*****************************************************
函数名称：QRect SystemTheme::micaScreenGeometry(int x, int y) const
入口参数：x、y为窗口左上角的逻辑坐标
出口参数：屏幕可用区域（逻辑坐标）
函数功能：同 ElaApplication 计算 ElaMica 底图映射的屏幕：多屏时取左上角所在屏幕，找不到或单屏时取主屏
*****************************************************/
QRect SystemTheme::micaScreenGeometry(int x, int y) const
{
    QScreen* screen = nullptr;
    if (QGuiApplication::screens().count() > 1)
    {
        screen = QGuiApplication::screenAt(QPoint(x, y));
    }
    if (screen == nullptr)
    {
        screen = QGuiApplication::primaryScreen();
    }
    return screen != nullptr ? screen->availableGeometry() : QRect();
}
