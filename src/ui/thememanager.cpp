/**
 * @file    thememanager.cpp
 * @brief   主题管理器实现 — QSS 样式切换
 *
 * 【资源路径格式】
 *   :/ 前缀 = Qt 资源系统（.qrc 编译到可执行文件中）
 *   无需外部文件，应用随处可用
 *
 * ==================== 小白课堂：QSS 是什么？ ====================
 *
 *   QSS（Qt Style Sheets）是 Qt 的样式表语言，语法和网页 CSS 非常像：
 *     QPushButton { background-color: #0078D4; color: white; }
 *   项目里准备了两个样式文件：
 *     app.qss       — 日间/浅色主题
 *     app_night.qss — 夜间/深色主题
 *   切换主题就是"换一个 .qss 文件重新加载"，不用改任何 C++ 界面代码。
 *
 * 【为什么图标要分两套？】
 *   深色背景上，黑色图标会看不清，所以夜间主题要用浅色版图标。
 *   iconPath() 就是根据当前主题返回正确的图标目录。
 */

#include "thememanager.h"

// ============================================================================
// qssPath() — 根据当前主题返回对应的样式表资源路径
// 三元运算符 ?: 的含义：条件成立取冒号左边，否则取右边
// ============================================================================
QString ThemeManager::qssPath() const
{
    return (m_theme == Night)
        ? QStringLiteral(":/styles/app_night.qss")   // 深色主题
        : QStringLiteral(":/styles/app.qss");         // 浅色主题
}

// ============================================================================
// iconPath() — 根据当前主题返回图标路径前缀
// 用法：QPixmap(manager.iconPath("btn_send.svg"))
// 夜间 → ":/icons/night/btn_send.svg"
// 日间 → ":/icons/btn_send.svg"
// ============================================================================
QString ThemeManager::iconPath(const QString &name) const
{
    return (m_theme == Night)
        ? QStringLiteral(":/icons/night/") + name    // 夜间浅色图标
        : QStringLiteral(":/icons/") + name;          // 日间普通图标
}

// ============================================================================
// setTheme() — 切换主题
// 只有主题真的变了才发信号，避免无意义的重复加载（QSS 重载有点耗时）
// themeChanged 信号 → MainWindow::applyTheme() → 重新读取 QSS 并应用到程序
// ============================================================================
void ThemeManager::setTheme(Theme theme)
{
    if (m_theme != theme) {
        m_theme = theme;
        emit themeChanged(theme);  // → MainWindow::applyTheme() → 重载 QSS
    }
}
