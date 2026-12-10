#ifndef MAINWINDOW_H
#define MAINWINDOW_H

/**
 * @file    mainwindow.h
 * @brief   主窗口 — App 层入口
 *
 * ==================== 新员工培训要点 ====================
 *
 * 【1. 架构位置】
 *   App 层 > UI 层 > Network 层 > Core 层
 *   MainWindow 在最上层，负责组装所有模块。
 *
 * 【2. QTabWidget 模式】
 *   每个通信模块是一个独立的 QWidget 标签页，互不干扰。
 *
 * 【3. 前向声明 vs #include】
 *   class SerialModule;  ← 前向声明，只需指针，编译快
 *   对比 #include "serialmodule.h" ← 需要完整定义
 *   规则：.h 中能用前向声明就不用 #include
 *
 * ==================== 练习题 ====================
 *
 * [练习1] 实现 SettingsManager（持久化存储）
 *   要求：用 QSettings 保存/恢复窗口大小和位置
 *   提示：在 closeEvent 中 saveGeometry()，构造函数中 restoreGeometry()
 *
 * [练习2] 实现 LanguageManager（多语言切换）
 *   要求：支持中文/英文切换
 *   提示：QTranslator + .ts 文件 + lupdate/lrelease 工具
 */

#include <QMainWindow>
#include <QTabWidget>
#include "thememanager.h"
#include "settingsmanager.h"
#include "languagemanager.h"
#include"QQuickWidget"

class SerialModule;
class UdpModule;
class TcpModule;
class HttpModule;
class MqttModule;   // 【新增】MQTT 标签页模块（前向声明，减少头文件依赖）
class ChartModule;  // 【图表模块】实时曲线页（前向声明，减少头文件依赖）

// TODO[练习1]: 添加 SettingsManager 头文件
// #include "settingsmanager.h"

// TODO[练习2]: 添加 LanguageManager 头文件
// #include "languagemanager.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void setupMenuBar();
    void setupStatusBar();
    void retranslateUi();
    void applyTheme(ThemeManager::Theme theme);

    // ========================================================================
    // [GDB 调试培训] 多场景调试函数
    // 每个函数对应一类经典 Bug，覆盖 GDB 主要功能
    // ========================================================================

    /** 场景1: 空指针解引用 — bt / info locals / print / frame */
    void debugNullPointer();

    /** 场景2: 栈缓冲区溢出 — info registers / disas / x/ 查看栈帧 */
    void debugStackOverflow();

    /** 场景3: 释放后使用 — watch / display / examine 内存 */
    void debugUseAfterFree();

    /** 场景4: 多层调用+数据损坏 — bt full / frame N / up / down / conditional bp */
    void debugCorruptedData();

    /** 场景5: 除零错误 — signal 相关 / handle / 浮点寄存器 */
    void debugDivByZero();

    QTabWidget *m_tabWidget = nullptr;

    SerialModule *m_serialModule = nullptr;
    UdpModule    *m_udpModule    = nullptr;
    TcpModule    *m_tcpModule    = nullptr;
    HttpModule   *m_httpModule   = nullptr;
    // 【新增】MQTT 模块：负责 Broker 连接、订阅/发布和 QML 界面
    MqttModule   *m_mqttModule   = nullptr;
    // 【图表模块】Chart 页：接收各模块的数据并实时绘制曲线
    ChartModule  *m_chartModule  = nullptr;
    // QQuickWidget *m_tcpQuickWidget = nullptr;
};

#endif // MAINWINDOW_H
