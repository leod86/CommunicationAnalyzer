#ifndef APPSYSTEMTHEME_H
#define APPSYSTEMTHEME_H

#include <QColor>
#include <QObject>
#include <QPalette>
#include <QQmlEngine>
#include <qqmlintegration.h>

class QEvent;

/*****************************************************
类名称：SystemTheme
类功能：向 QML 暴露系统主题模式、生效的深浅色和系统强调色
*****************************************************/
class SystemTheme : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // 主题模式：0 跟随系统，1 浅色，2 深色，保存在 window 组的 appearance/themeMode。
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged FINAL)
    // 当前生效的深色状态，由主题模式与系统配色共同决定。
    Q_PROPERTY(bool dark READ isDark NOTIFY darkChanged FINAL)
    // 系统强调色，取系统调色板的强调色，系统配色变化时更新。
    Q_PROPERTY(QColor accent READ accent NOTIFY accentChanged FINAL)
    // 图标字体族名，优先使用 Segoe Fluent Icons。
    Q_PROPERTY(QString iconFont READ iconFont CONSTANT FINAL)
    // 系统是否支持 Mica 背景（Windows 11 22H2 及以上）。
    Q_PROPERTY(bool micaSupported READ micaSupported CONSTANT FINAL)
    // 用户是否开启 Mica 背景，保存在 appearance/mica，默认开启。
    Q_PROPERTY(bool micaEnabled READ micaEnabled WRITE setMicaEnabled NOTIFY micaChanged FINAL)
    // 当前是否生效 Mica：系统支持且用户开启。
    Q_PROPERTY(bool mica READ mica NOTIFY micaChanged FINAL)

public:
    // 主题模式取值。
    enum ThemeMode
    {
        FollowSystem = 0, // 跟随系统深浅色
        Light = 1,        // 强制浅色
        Dark = 2          // 强制深色
    };
    Q_ENUM(ThemeMode)

    // 创建主题对象并读取用户设置。
    explicit SystemTheme(QObject* parent = nullptr);
    // 释放主题对象。
    ~SystemTheme() override;

    // 返回主题模式。
    int mode() const;
    // 设置主题模式并持久化。
    void setMode(int mode);

    // 返回当前是否生效深色。
    bool isDark() const;
    // 返回系统强调色。
    QColor accent() const;
    // 返回图标字体族名。
    QString iconFont() const;
    // 返回系统是否支持 Mica。
    bool micaSupported() const;
    // 返回用户是否开启 Mica。
    bool micaEnabled() const;
    // 设置用户是否开启 Mica 并持久化。
    void setMicaEnabled(bool enabled);
    // 返回当前是否生效 Mica。
    bool mica() const;

signals:
    // 主题模式变化信号。
    void modeChanged();
    // 生效深浅色变化信号。
    void darkChanged();
    // 系统强调色变化信号。
    void accentChanged();
    // Mica 开关变化信号。
    void micaChanged();

protected:
    // 捕获应用配色变化事件。
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    // 系统配色变化时重新计算生效深色与强调色。
    void applySystemPalette();

    int _mode = FollowSystem; // 当前主题模式
    bool _systemDark = false; // 系统当前是否为深色
    QColor _accent;           // 系统强调色
    QString _iconFont;        // 图标字体族名
    bool _micaSupported = false; // 系统是否支持 Mica
    bool _micaEnabled = true;    // 用户是否开启 Mica
};

#endif // APPSYSTEMTHEME_H
