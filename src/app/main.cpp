/**
 * @file    main.cpp
 * @brief   应用程序入口 — Qt 事件驱动模型演示
 *
 * ==================== 新员工培训要点 ====================
 *
 * 【main() 的 6 步启动流程】
 *   1. 创建 QApplication（全局唯一，管理事件循环）
 *   2. 初始化全局服务（主题等）
 *   3. 加载翻译文件（TODO[练习2]）
 *   4. 加载样式表（QSS）
 *   5. 创建并显示主窗口（TODO[练习1]：恢复窗口状态）
 *   6. 进入事件循环 app.exec()
 *
 * 【事件循环】
 *   app.exec() = 程序在这里等待用户操作
 *   鼠标点击/键盘/定时器/串口数据 → Qt 事件系统 → 信号槽 → 你的代码
 *
 * 【练习题】
 *   TODO[练习1] — SettingsManager：QSettings 持久化窗口状态
 *   TODO[练习2] — LanguageManager：QTranslator 多语言切换
 */

#include "mainwindow.h"
#include "thememanager.h"
#include "settingsmanager.h"
#include "languagemanager.h"

#include <QApplication>
#include <QTranslator>
#include <QLibraryInfo>
#include <QFile>
#include <QDir>

int main(int argc, char *argv[])
{
    // ================================================================
    // 第 1 步：创建 QApplication（必须是第一个 Qt 对象）
    // ================================================================
    QApplication app(argc, argv);
    //
    Q_INIT_RESOURCE(resources);
    app.setApplicationName("SDA_Demo");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("SDA_Project");

    // ================================================================
    // 第 2 步：初始化全局服务
    // ================================================================

    // 配置持久化：恢复上次的主题和语言（不再写死日间主题）
    auto *settings = SettingsManager::instance();
    auto *themeMgr = ThemeManager::instance();
    themeMgr->setTheme(static_cast<ThemeManager::Theme>(settings->theme()));

    // 加载应用翻译（中文 / English / 日本語）—— 翻译器在此刻才真正安装
    // 必须在 MainWindow 构造之前调用，这样窗口第一帧就是正确语言，不会中英混排
    LanguageManager::instance()->setLanguage(
        static_cast<LanguageManager::Language>(settings->language()));

    // ================================================================
    // 第 3 步：加载翻译文件
    // ================================================================
    // TODO[练习2] — 实现翻译加载
    //   1. 加载 Qt 自身的翻译（QLibraryInfo::TranslationsPath）
    //   2. 加载应用翻译（.qm 文件，由 .ts 编译生成）
    //   3. app.installTranslator(&translator)
    //
    //   QTranslator qtTranslator;
    //   qtTranslator.load(QLocale::system(), "qt", "_",
    //       QLibraryInfo::path(QLibraryInfo::TranslationsPath));
    //   app.installTranslator(&qtTranslator);

    // ================================================================
    // 第 4 步：加载样式表（QSS — 类似 CSS 的 Qt 样式语言）
    // ================================================================
    QFile qssFile(themeMgr->qssPath());
    if (qssFile.open(QFile::ReadOnly)) {
        app.setStyleSheet(QString::fromUtf8(qssFile.readAll()));
        qssFile.close();
    }

    // ================================================================
    // 第 5 步：创建并显示主窗口
    // ================================================================
    MainWindow mainWindow;

    // TODO[练习1] — 恢复窗口状态
    //    if (!settings->windowGeometry().isEmpty())
    //        mainWindow.restoreGeometry(settings->windowGeometry());

    mainWindow.show();

    // ================================================================
    // 第 6 步：进入事件循环
    // ================================================================
    // app.exec() 之前 → 窗口还没开始"工作"
    // app.exec() 内部 → 事件循环在不断处理用户操作
    // app.exec() 返回   → 窗口已关闭，程序准备退出
    return app.exec();
}
