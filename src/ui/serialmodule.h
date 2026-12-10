/**
 * @file    serialmodule.h
 * @brief   串口通信模块 — UI + Backend 组装（UI 层）
 *
 * ==================== 新员工必读 ====================
 *
 * 【如何新增一个通信模块（三步走）】
 *   1. 继承 ModuleBase
 *   2. 实现 open() / close() / writeData() / moduleName() 四个纯虚函数
 *   3. 往 m_configLayout 里塞自己的配置控件
 *   现有代码零修改 — 这就是"开闭原则"（对扩展开放，对修改关闭）
 *
 * 【Backend 与 Module 的关系】
 *   SerialBackend（协议层）：打开串口、收发数据、错误处理
 *   SerialModule（UI 层）：配置界面、数据展示、按钮响应
 *   通过信号槽连接：Backend::dataReceived → Module::appendRxData
 *   这就是分层架构的价值：各层专注自己的事
 *
 * 【本模块没有用 QML，和其他模块有什么区别？】
 *   串口模块用的是传统的 .ui 文件（Qt Designer 拖控件生成），
 *   编译后生成 ui_serialconfig.h，C++ 直接拿控件指针操作。
 *   TCP/UDP/HTTP/MQTT 用的是 QML 声明式界面。
 *   两种方式并存，正好可以对比学习：
 *     .ui 方式：控件在 C++ 里直接访问，精确、类型安全
 *     QML 方式：界面和逻辑分离，界面改起来更灵活
 *
 * 【为什么有个 QTimer 扫描定时器？】
 *    USB 转串口设备经常热插拔。每秒枚举一次系统串口列表，
 *   发现变化就刷新下拉框，用户不用手动点"刷新"也能看到新插入的设备。
 */

#ifndef SERIALMODULE_H
#define SERIALMODULE_H

#include "modulebase.h"
#include "serialbackend.h"
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QTimer>

class LedIndicator;

class SerialModule : public ModuleBase
{
    Q_OBJECT

public:
    explicit SerialModule(QWidget *parent = nullptr);
    ~SerialModule() override;

    // ===== 实现 ModuleBase 纯虚函数 =====
    bool    open() override;    ///< 从配置控件读取参数 → Backend::open()
    void    close() override;   ///< Backend::close()
    qint64  writeData(const QByteArray &data) override;  ///< Backend::write()
    QString moduleName() const override { return "Serial"; }

    void retranslateUi() override;  ///< 语言切换时重新翻译

private slots:
    void onOpenCloseClicked();
    void onRefreshClicked();
    void onSaveConfigClicked();
    void onLoadConfigClicked();
    void onScanTimer();   ///< 每秒检查是否有新串口插入/拔出

private:
    void setupConfigUi();
    void refreshPortList();
    void updateStatus(bool connected);

    // 配置控件（从 serialconfig.ui 中获取）
    QComboBox    *m_portCombo     = nullptr;
    QComboBox    *m_baudCombo     = nullptr;
    QComboBox    *m_dataBitsCombo = nullptr;
    QComboBox    *m_stopBitsCombo = nullptr;
    QComboBox    *m_parityCombo   = nullptr;
    QComboBox    *m_flowCombo     = nullptr;
    QPushButton  *m_openBtn       = nullptr;
    QPushButton  *m_refreshBtn    = nullptr;
    QPushButton  *m_saveBtn       = nullptr;
    QPushButton  *m_loadBtn       = nullptr;
    LedIndicator *m_led           = nullptr;

    // 标签（retranslateUi 翻译用）
    QLabel *m_portLabel = nullptr, *m_baudLabel = nullptr;
    QLabel *m_dataLabel = nullptr, *m_stopLabel = nullptr;
    QLabel *m_parityLabel = nullptr, *m_flowLabel = nullptr;

    SerialBackend *m_backend = nullptr;  ///< 串口后端（Network 层）
    QTimer *m_scanTimer = nullptr;       ///< 串口热插拔扫描定时器
};

#endif // SERIALMODULE_H
