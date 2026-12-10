/**
 * @file    udpmodule.h
 * @brief   UDP 通信模块 — QML + C++ 混合编程示例（UI 层）
 *
 * ==================== 新员工必读 ====================
 *
 * 【QML + C++ 混合编程】
 *   本模块用 QML 做配置界面，与 SerialModule（纯 QWidget + .ui）
 *   形成对比，展示两种 UI 技术的差异：
 *
 *   SerialModule: C++ 读取 QComboBox/QSpinBox → Backend::open()
 *   UdpModule:    QML 按钮 onClicked → C++ slot → Backend::bind()
 *
 * 【Q_INVOKABLE vs public slot】
 *   两者都能被 QML 调用。区别：
 *     - public slot：Qt 传统的槽机制，可以被信号连接
 *     - Q_INVOKABLE：更轻量，仅标记"可被 QML 调用"
 *   本模块用 Q_INVOKABLE 因为只需要 QML 调用，不需要信号连接。
 *
 * 【Q_PROPERTY 暴露给 QML】
 *   在 QML 中可以像普通属性一样读写：
 *     root.module.localPort  // 读取
 *     root.module.localPort = 5000  // 写入（调用 setter）
 *   对比 SerialModule 的 C++ 直接操作控件：
 *     m_portCombo->currentText()  // C++ 方式
 *   两种方式的取舍：属性绑定更声明式，直接操作更精确。
 *
 * 【本类的位置】
 *   UdpUI.qml（界面）→ UdpModule（本类，适配层）→ UdpBackend（网络层）
 *   配置参数保存在本类成员变量里，通过 Q_PROPERTY 和 QML 双向同步。
 */

#ifndef UDPMODULE_H
#define UDPMODULE_H

#include "modulebase.h"
#include "udpbackend.h"
#include <QQuickWidget>

class LedIndicator;

class UdpModule : public ModuleBase
{
    Q_OBJECT

    // ==================== 暴露给 QML 的属性 ====================
    // READ：C++ 读函数；WRITE：C++ 写函数；NOTIFY：值变化时发的信号
    // QML 里写 module.localPort = 6000 会自动调用 setLocalPort(6000)
    Q_PROPERTY(int localPort READ localPort WRITE setLocalPort NOTIFY localPortChanged)
    Q_PROPERTY(QString targetIp READ targetIp WRITE setTargetIp NOTIFY targetIpChanged)
    Q_PROPERTY(int targetPort READ targetPort WRITE setTargetPort NOTIFY targetPortChanged)
    Q_PROPERTY(bool broadcast READ broadcast WRITE setBroadcast NOTIFY broadcastChanged)

public:
    explicit UdpModule(QWidget *parent = nullptr);
    ~UdpModule() override;

    // ===== ModuleBase 纯虚函数 =====
    bool    open() override;

    // ========================================================================
    // 【BUG#5 解绑后不能再绑定 — 修复点】
    // 原代码 close() 没有 Q_INVOKABLE，QML 的 UdpUI.qml 里点"解绑"调用
    // module.close() 根本调不到 → backend 的 socket 没有被 close，
    // 端口一直被占用、m_isOpen 也没复位 → 再点"绑定"时失败/无反应。
    // 和 TCP 的 BUG#1 是同一类问题。加 Q_INVOKABLE 后 QML 才能调到。
    //
    // 【教训】只要 QML 要调的函数，必须加 Q_INVOKABLE，否则静默失效！
    // ========================================================================
    Q_INVOKABLE void close() override;

    /// 基类的发送接口：把数据发到 targetIp:targetPort
    qint64  writeData(const QByteArray &data) override;
    QString moduleName() const override { return "UDP"; }
    void    retranslateUi() override;

    // ===== QML 可调用的方法 =====

    /**
     * 用 QML 界面上的参数绑定 UDP 端口
     * @param localPort      本地监听端口
     * @param targetIp       目标 IP
     * @param targetPort     目标端口
     * @param enableBroadcast 是否广播（开启后目标 IP 强制为 255.255.255.255）
     */
    Q_INVOKABLE void openWithParams(int localPort, const QString &targetIp,
                                     int targetPort, bool enableBroadcast);

    /// 把当前参数保存到配置文件
    Q_INVOKABLE void saveConfig(int localPort, const QString &targetIp, int targetPort);

    /// 从配置文件恢复参数
    Q_INVOKABLE void loadConfig();

    /// 获取本机 IP 列表（用逗号拼接成一个字符串，方便 QML 显示）
    Q_INVOKABLE QString localAddresses() const;

    // ===== QML 可读写的属性 getter / setter =====
    int localPort() const { return m_localPort; }
    void setLocalPort(int port);
    QString targetIp() const { return m_targetIp; }
    void setTargetIp(const QString &ip);
    int targetPort() const { return m_targetPort; }
    void setTargetPort(int port);
    bool broadcast() const { return m_broadcast; }
    void setBroadcast(bool b);

signals:
    // 属性变化信号，通知 QML 刷新绑定
    void localPortChanged();
    void targetIpChanged();
    void targetPortChanged();
    void broadcastChanged();

private slots:
    /// 后端绑定状态变化时的处理（主要用于异常断开时复位 UI）
    void onStatusChanged(bool bound);

private:
    /// 加载 UdpUI.qml，注入 C++ 对象
    void setupQmlUi();

    /// 底层通信对象
    UdpBackend  *m_backend     = nullptr;

    /// 承载 QML 界面的 QWidget 容器
    QQuickWidget *m_quickWidget = nullptr;

    // ===== 配置参数（QML 属性绑定到这些变量）=====
    int     m_localPort   = 5000;          ///< 默认本地端口
    QString m_targetIp    = "127.0.0.1";   ///< 默认目标 IP（本机）
    int     m_targetPort  = 5001;          ///< 默认目标端口
    bool    m_broadcast   = false;         ///< 默认不广播
};

#endif // UDPMODULE_H
