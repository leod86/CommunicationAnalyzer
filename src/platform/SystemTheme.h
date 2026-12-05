#ifndef APPSYSTEMTHEME_H
#define APPSYSTEMTHEME_H

#include <QColor>
#include <QObject>
#include <QRect>
#include <QQmlEngine>
#include <qqmlintegration.h>

/*****************************************************
类名称：SystemTheme
类功能：向 QML 暴露外观设置（主题、窗口效果、导航栏模式、页面切换动画）、Windows 强调色与图标字体，
        设置键与旧版 Ela 界面一致，升级后沿用用户原有选择
*****************************************************/
class SystemTheme : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // 主题：0 浅色，1 深色，保存在 appearance/theme。
    Q_PROPERTY(int theme READ theme WRITE setTheme NOTIFY themeChanged FINAL)
    // 当前是否为深色。
    Q_PROPERTY(bool dark READ isDark NOTIFY themeChanged FINAL)
    // 窗口效果：0 Normal，1 ElaMica，2 Mica，3 Mica-Alt，4 Acrylic，5 Dwm-Blur，保存在 appearance/windowDisplayMode。
    Q_PROPERTY(int windowDisplayMode READ windowDisplayMode WRITE setWindowDisplayMode NOTIFY windowDisplayModeChanged FINAL)
    // 左侧导航栏模式：0 自动，1 最小，2 紧凑，3 展开，保存在 appearance/navigationMode。
    Q_PROPERTY(int navigationMode READ navigationMode WRITE setNavigationMode NOTIFY navigationModeChanged FINAL)
    // 页面切换动画：0 无，1 弹出，2 缩放，3 翻转，4 模糊，保存在 appearance/stackSwitchMode。
    Q_PROPERTY(int stackSwitchMode READ stackSwitchMode WRITE setStackSwitchMode NOTIFY stackSwitchModeChanged FINAL)
    // 图标字体族名（随程序打包的 ElaAwesome）。
    Q_PROPERTY(QString iconFont READ iconFont CONSTANT FINAL)
    // Windows 内部版本号，用于判断系统背景效果是否可用；非 Windows 为 0。
    Q_PROPERTY(int windowsBuild READ windowsBuild CONSTANT FINAL)
    // 是否读到了 Windows 强调色。
    Q_PROPERTY(bool systemAccentAvailable READ systemAccentAvailable NOTIFY systemAccentChanged FINAL)
    // 浅色主题下使用的系统强调色（AccentPalette 的 Dark1，同 Windows 11 应用）。
    Q_PROPERTY(QColor systemAccentLight READ systemAccentLight NOTIFY systemAccentChanged FINAL)
    // 深色主题下使用的系统强调色（AccentPalette 的 Light2）。
    Q_PROPERTY(QColor systemAccentDark READ systemAccentDark NOTIFY systemAccentChanged FINAL)

public:
    // 创建主题对象，读取外观设置并加载图标字体。
    explicit SystemTheme(QObject* parent = nullptr);
    // 释放主题对象。
    ~SystemTheme() override;

    // 返回/设置主题。
    int theme() const;
    void setTheme(int theme);
    // 返回当前是否为深色。
    bool isDark() const;
    // 返回/设置窗口效果。
    int windowDisplayMode() const;
    void setWindowDisplayMode(int mode);
    // 返回/设置导航栏模式。
    int navigationMode() const;
    void setNavigationMode(int mode);
    // 返回/设置页面切换动画。
    int stackSwitchMode() const;
    void setStackSwitchMode(int mode);
    // 返回图标字体族名。
    QString iconFont() const;
    // 返回 Windows 内部版本号。
    int windowsBuild() const;
    // 返回系统强调色是否可用及浅色/深色主题下的取值。
    bool systemAccentAvailable() const;
    QColor systemAccentLight() const;
    QColor systemAccentDark() const;

    // 重新读取 Windows 强调色，变化时发出 systemAccentChanged。
    Q_INVOKABLE void refreshSystemAccent();

    // 在浅色与深色之间切换（标题栏主题按钮）。
    Q_INVOKABLE void toggleTheme();
    // 返回 ElaMica 底图对应的屏幕可用区域（同 Ela：多屏时取窗口左上角所在屏幕，否则取主屏）。
    Q_INVOKABLE QRect micaScreenGeometry(int x, int y) const;

signals:
    // 主题变化信号。
    void themeChanged();
    // 窗口效果变化信号。
    void windowDisplayModeChanged();
    // 导航栏模式变化信号。
    void navigationModeChanged();
    // 页面切换动画变化信号。
    void stackSwitchModeChanged();
    // 系统强调色变化信号。
    void systemAccentChanged();

private:
    // 写入一个外观设置。
    static void saveValue(const char* key, int value);

    int _theme = 0;             // 主题
    int _windowDisplayMode = 0; // 窗口效果
    int _navigationMode = 0;    // 导航栏模式
    int _stackSwitchMode = 1;   // 页面切换动画
    int _windowsBuild = 0;      // Windows 内部版本号
    QString _iconFont;          // 图标字体族名
    QColor _systemAccentLight;  // 浅色主题下的系统强调色，无效表示未读到
    QColor _systemAccentDark;   // 深色主题下的系统强调色
};

#endif // APPSYSTEMTHEME_H
