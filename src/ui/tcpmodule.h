/**
 * @file    tcpmodule.h
 * @brief   TCP 功能模块 — QML 界面 ↔ TcpBackend 之间的适配层
 *
 * ==================== 小白课堂：这个文件解决过什么问题？ ====================
 *
 *   之前用户反馈"TCP 能绑定但解绑没反应"，根因就在这个头文件里：
 *   QML 里点"解绑"按钮调用 module.close()，但 close() 当时只是普通
 *   C++ 函数，QML 根本看不见它（不会报错，就是静默无反应）。
 *
 *   修复方法：给 close() 加 Q_INVOKABLE 宏。
 *   对比：绑定用的 listen()/connectToHost() 一开始就带 Q_INVOKABLE，
 *   所以绑定一直正常 —— 这个对比很好地说明了 Q_INVOKABLE 的作用。
 *
 * 【本类和 TcpBackend 的分工】
 *   TcpModule：管 UI、管 QML 调用、管配置记忆（端口/IP）
 *   TcpBackend：管真正的 socket 连接、收发数据、错误处理
 */

#ifndef TCPMODULE_H
#define TCPMODULE_H

#include <QWidget>
#include "modulebase.h"
#include "tcpbackend.h"
#include <QQuickWidget> // 记得包含

class TcpModule : public ModuleBase
{
    Q_OBJECT

public:
    explicit TcpModule(QWidget *parent = nullptr);
    ~TcpModule() override;

    /// 实现基类接口。TCP 的"打开"由 listen()/connectToHost() 具体完成
    bool    open() override;

    // ========================================================================
    // 【BUG#1 解绑没反应 — 修复点】
    // 原来这里只是 `void close() override;`，没有 Q_INVOKABLE。
    // QML 的 TcpUI.qml 里点"解绑"调用 module.close()，但 QML 只能调用
    // Q_INVOKABLE 或 slot，普通 C++ 成员函数对 QML 不可见 → 点击无任何反应，
    // 切走再切回状态还是"已绑定"。加上 Q_INVOKABLE 后 QML 才能调到。
    // 对比：绑定用的 listen()/connectToHost() 本来就有 Q_INVOKABLE，所以能绑定。
    //
    // 【小白记住】凡是要给 QML 调用的函数，前面必须加 Q_INVOKABLE！
    // ========================================================================
    Q_INVOKABLE void close() override;

    /// 实现基类的发送接口：把发送框里的数据写入 TCP 连接
    qint64  writeData(const QByteArray &data) override;
    QString moduleName() const override { return "TCP"; }
    void    retranslateUi() override;

    // ==================== 下面这些都要给 QML 调用 ====================

    /// 服务端模式：监听指定端口。返回 true 表示监听成功
    Q_INVOKABLE bool listen(int port);

    /// 客户端模式：连接指定 IP 和端口
    Q_INVOKABLE bool connectToHost(const QString &ip, int port);

    /// 获取本机 IP 列表，填进 UI 下拉框
    Q_INVOKABLE QStringList localAddresses();

    /// 查询当前是否已绑定/连接，UI 用它更新状态灯
    Q_INVOKABLE bool isBound() const;

signals:
    /// 连接状态变化（转发自 TcpBackend）
    void statusChanged(bool bound);
    /// 收到数据（转发自 TcpBackend），MainWindow 会连到 Chart 模块
    void dataReceived(const QByteArray &data);

private:
    /// 搭建 QML 界面：创建 QQuickWidget、加载 TcpUI.qml、
    /// 把 module/backend 注入 QML 上下文
    void setupQmlUi();

    /// 底层通信对象
    TcpBackend *m_backend = nullptr;

    // ✅ 必须加上这一行，告诉编译器这个成员变量存在！
    // QQuickWidget 是"在 QWidget 程序里嵌入 QML 页面"的容器控件
    QQuickWidget *m_quickWidget = nullptr;

    // ===== 配置和状态记忆 =====
    int m_currentMode = 0;         ///< 当前模式：0=客户端 1=服务端（供 UI 显示）
    quint16 m_lastPort = 5000;     ///< 上次使用的端口，保存配置用
    QString m_lastIp = "127.0.0.1";///< 上次使用的 IP，保存配置用
};

#endif // TCPMODULE_H
