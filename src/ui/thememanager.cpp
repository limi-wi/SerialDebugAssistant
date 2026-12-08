/**
 * @file    thememanager.cpp
 * @brief   主题管理器实现 — QSS 样式切换
 *
 * 【资源路径格式】
 *   :/ 前缀 = Qt 资源系统（.qrc 编译到可执行文件中）
 *   无需外部文件，应用随处可用
 */
#include "thememanager.h"

QString ThemeManager::qssPath() const
{
    return (m_theme == Night)
        ? QStringLiteral(":/styles/app_night.qss")   // 深色主题
        : QStringLiteral(":/styles/app.qss");         // 浅色主题
}

QString ThemeManager::iconPath(const QString &name) const
{
    return (m_theme == Night)
        ? QStringLiteral(":/icons/night/") + name    // 夜间浅色图标
        : QStringLiteral(":/icons/") + name;          // 日间普通图标
}

void ThemeManager::setTheme(Theme theme)
{
    if (m_theme != theme) {
        m_theme = theme;
        emit themeChanged(theme);  // → MainWindow::applyTheme() → 重载 QSS
    }
}
