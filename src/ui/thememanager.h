/**
 * @file    thememanager.h
 * @brief   主题管理器 — 日间/夜间主题切换（单例模式）
 *
 * ==================== 新员工必读 ====================
 *
 * 【单例模式 (Singleton Pattern)】
 *   全应用只有一个 ThemeManager 实例，通过 instance() 获取：
 *     ThemeManager::instance()->setTheme(ThemeManager::Night);
 *
 *   C++ 单例标准写法（C++11 起线程安全）：
 *     static ThemeManager* instance() {
 *         static ThemeManager mgr;  // 首次调用时构造，程序退出时析构
 *         return &mgr;
 *     }
 *
 * 【QSS (Qt Style Sheets)】
 *   类似 CSS，可以全局改变 Qt 控件外观：
 *     QPushButton { background: #0078D4; color: white; border-radius: 4px; }
 *
 *   qssPath() 返回对应主题的 QSS 文件路径：
 *     Day   → :/styles/app.qss      (白底深字)
 *     Night → :/styles/app_night.qss (深底浅字)
 *
 * 【SVG 图标切换】
 *   白天用普通图标，夜间用 night/ 子目录下的浅色图标：
 *     Day   → :/icons/tab_serial.svg
 *     Night → :/icons/night/tab_serial.svg
 */

#ifndef THEMEMANAGER_H
#define THEMEMANAGER_H

#include <QObject>
#include <QString>

class ThemeManager : public QObject
{
    Q_OBJECT

public:
    enum Theme { Day = 0, Night = 1 };

    /// 获取全局唯一实例（单例模式）
    static ThemeManager* instance() {
        static ThemeManager mgr;
        return &mgr;
    }

    Theme currentTheme() const { return m_theme; }

    /// 返回 QSS 样式表文件路径（:/styles/app.qss 或 app_night.qss）
    QString qssPath() const;

    /// 返回图标路径（自动根据主题选择 day/night 子目录）
    QString iconPath(const QString &name) const;

public slots:
    void setTheme(Theme theme);

signals:
    void themeChanged(Theme theme);  ///< 主题切换通知

private:
    ThemeManager() = default;  // 私有构造函数 — 外部不能 new
    Theme m_theme = Day;
};

#endif // THEMEMANAGER_H
