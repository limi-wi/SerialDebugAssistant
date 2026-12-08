/**
 * @file    modulebase.h
 * @brief   模块抽象基类 — 所有通信模块的公共父类（Core 层）
 *
 * ==================== 新员工必读 ====================
 *
 * 【什么是 ModuleBase？】
 *   串口模块和 UDP 模块都有一个共同点：
 *     - 都需要"配置区"（各自不同的配置控件）
 *     - 都需要"接收区"（显示收到的数据）
 *     - 都需要"发送区"（输入要发送的数据）
 *     - 都需要"发送/清空"按钮、"Hex 显示/发送"复选框
 *
 *   如果把收发区、按钮栏在每个模块里重复创建，代码 ≈ 重复 2 倍。
 *   解决方案：抽象基类 — 把公共 UI 和逻辑放在基类，子类只写差异部分。
 *
 * 【这就是面向对象的精髓】
 *   "把变化的部分留给子类，不变的部分放在基类"
 *
 *   基类（ModuleBase）提供：
 *     ✓ 配置区容器 (m_configGroupBox)
 *     ✓ 接收区 (m_rxEdit, QTextEdit 只读)
 *     ✓ 发送区 (m_txEdit, QTextEdit 可编辑)
 *     ✓ Hex 显示/发送复选框
 *     ✓ 发送/清空按钮
 *     ✓ 状态栏
 *
 *   子类（SerialModule / UdpModule）只需要：
 *     1. 继承 ModuleBase
 *     2. 实现 4 个纯虚函数：open() / close() / writeData() / moduleName()
 *     3. 往 m_configLayout 里塞自己的配置控件
 *
 * 【纯虚函数 = 子类必须实现】
 *   virtual bool open() = 0;   ← "= 0" 表示纯虚函数
 *   包含纯虚函数的类 = 抽象类，不能直接实例化
 *   必须由子类 override 后才能 new
 *
 * 【依赖关系】
 *   ModuleBase 属于 Core 层（最底层），只能依赖 Qt6::Widgets，
 *   不能依赖项目的其他任何模块。
 */

#ifndef MODULEBASE_H
#define MODULEBASE_H

#include <QWidget>
#include <QTextEdit>
#include <QPushButton>
#include <QCheckBox>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>

class ModuleBase : public QWidget
{
    Q_OBJECT  ///< Qt 元对象系统：启用信号槽、属性、国际化

public:
    explicit ModuleBase(QWidget *parent = nullptr);
    virtual ~ModuleBase();

    // ==================== 纯虚函数 — 子类"合同" ====================
    // 不管底层是什么协议（串口/UDP），对外都提供这四个操作。
    // MainWindow 不需要知道当前激活的是哪个模块，统一调用这些方法。
    // 这就是"多态"（Polymorphism）的实际应用。

    virtual bool open() = 0;           ///< 打开通信连接（串口打开 / UDP 绑定）
    virtual void close() = 0;          ///< 关闭通信连接
    virtual qint64 writeData(const QByteArray &data) = 0;  ///< 写入数据到设备
    virtual QString moduleName() const = 0;  ///< 返回模块名称（用于日志）

    // ==================== 公共方法 — 所有模块共享 ====================

    /// 将接收到的原始数据显示在接收区（自动处理 Hex/文本切换）
    void appendRxData(const QByteArray &data);

    /// 追加系统日志（带时间戳 + 颜色），与数据分开显示
    void appendLog(const QString &text, const QColor &color = Qt::blue);

    void clearRx() { m_rxEdit->clear(); }
    void clearTx() { m_txEdit->clear(); }

    /// 语言切换时重新翻译 UI 文本（子类可 override 添加翻译）
    virtual void retranslateUi();

signals:
    void dataSent(const QByteArray &data);       ///< 数据已发送
    void dataReceived(const QByteArray &data);   ///< 数据已收到（供外部监听）
    void statusChanged(bool connected);          ///< 连接状态变化

protected slots:
    // 按钮和复选框的回调
    void onSendClicked();           ///< "发送"按钮 → writeData()
    void onClearRxClicked();        ///< "清接收"按钮
    void onClearTxClicked();        ///< "清发送"按钮
    void onHexDisplayToggled(bool checked);  ///< Hex 显示切换
    void onHexSendToggled(bool checked);     ///< Hex 发送切换

protected:
    // ==================== UI 控件 — 子类可直接访问 ====================

    QGroupBox   *m_configGroupBox;   ///< 配置区容器（子类往里加控件）
    QGroupBox   *m_rxGroupBox;       ///< 接收区容器
    QGroupBox   *m_txGroupBox;       ///< 发送区容器
    QHBoxLayout *m_actionLayout;     ///< 操作按钮栏（不受 setUiEnabled 影响）
    QVBoxLayout *m_configLayout;     ///< 配置区布局

    QTextEdit  *m_rxEdit;           ///< 接收区（只读，Consolas 等宽字体）
    QCheckBox  *m_hexDisplayChk;    ///< "Hex 显示"复选框

    QTextEdit  *m_txEdit;           ///< 发送区（用户输入待发送数据）
    QCheckBox  *m_hexSendChk;       ///< "Hex 发送"复选框

    QPushButton *m_sendBtn;         ///< "发送"按钮
    QPushButton *m_clearRxBtn;      ///< "清空接收区"按钮
    QPushButton *m_clearTxBtn;      ///< "清空发送区"按钮

    QLabel *m_statusLabel;          ///< 状态标签："● 已连接" / "● 未连接"

    bool m_isOpen = false;          ///< 当前是否已连接（子类维护）

    // ==================== 工具函数 ====================

    /// QByteArray → Hex 字符串（如 {0x48,0x65} → "48 65"）
    static QString toHexString(const QByteArray &data, const QString &sep = " ");

    /// Hex 字符串 → QByteArray（如 "48 65" → {0x48,0x65}）
    static QByteArray fromHexString(const QString &hexStr);

    /// 构建公共 UI 框架（构造函数中调用一次）
    void initUi();

    /// 启用/禁用配置区（连接后锁定配置，防误操作）
    void setUiEnabled(bool enabled);
};

#endif // MODULEBASE_H
