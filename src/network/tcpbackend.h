/**
 * @file    tcpbackend.h
 * @brief   TCP 通信后端 — 同时支持"客户端"和"服务端"两种模式（Network 层）
 *
 * ==================== 小白课堂：TCP 是什么？ ====================
 *
 * 【一句话理解 TCP】
 *   TCP 就像打电话：先拨号接通（三次握手），再通话，最后挂断。
 *   它保证数据不丢、不重复、按顺序到达 —— 这叫"可靠传输"。
 *
 * 【本类支持两种角色】
 *   1. 客户端（Client）：主动去连别人的服务器，例如连接 127.0.0.1:8888
 *   2. 服务端（Server）：自己监听一个端口，等别人来连，例如监听 0.0.0.0:8888
 *
 * 【两个关键 Qt 类，别搞混】
 *   QTcpServer：只负责"监听端口 + 接受连接"，它自己不收发数据
 *   QTcpSocket：真正负责"收发数据"的通道
 *   → 客户端模式下只有一个 socket；服务端模式下 server 接受到连接后，
 *     也会生成一个 socket，此后收发数据都靠这个 socket
 *
 * 【本类为什么重要】
 *   UI 层（TcpModule）只调用 connectToHost()/listen()/writeData() 这几个简单方法，
 *   完全不用关心 socket 内部细节。以后换通信库，只要这几个方法不变，UI 一行都不用改。
 */

#ifndef TCPBACKEND_H
#define TCPBACKEND_H

#include <QObject>
#include <QTcpSocket>
#include <QTcpServer>
#include <QNetworkInterface>

/**
 * 枚举：当前处于哪种模式
 * enum class 是"强类型枚举"，必须用 TcpMode::Client 这种写法，
 * 不会和别处的 Client 名字冲突，比老式 enum 更安全。
 */
enum class TcpMode {
    Client,  ///< 客户端：主动连接远程主机
    Server   ///< 服务端：监听本地端口，等待别人连接
};

class TcpBackend : public QObject
{
    Q_OBJECT  // 启用信号槽机制

public:
    explicit TcpBackend(QObject *parent = nullptr);
    ~TcpBackend() override;

    // ==================== 核心接口 ====================

    /**
     * 客户端模式：连接到指定主机
     * @param host 主机地址，可以是 IP（127.0.0.1）或域名（www.baidu.com）
     * @param port 端口号（1~65535），例如 8888
     * @return 是否"成功发起连接"。注意：true 只代表调用成功，
     *         真正的连接结果要等 connected() 或 errorOccurred() 信号
     */
    bool connectToHost(const QString &host, quint16 port);

    /**
     * 服务端模式：监听本地端口
     * @param port 要监听的端口。如果返回 false，通常是端口被别的程序占用了
     */
    bool listen(quint16 port);

    /**
     * 【修复过的方法】关闭连接 / 停止监听
     * 这里特意先 disconnect 信号，再 abort() + deleteLater()，最后把指针置空。
     * 为什么？因为 socket 销毁过程中还会发出 disconnected 信号，
     * 如果不提前断开连接，UI 会收到"假断开"通知，导致状态显示来回跳。
     * 这是之前 TCP 绑定状态抖动问题的重要修复点。
     */
    void close();

    /// 把数据写进当前 socket（只有连接建立后才能成功）
    qint64 writeData(const QByteArray &data);

    /// 当前是否已经连接/监听成功。UI 用它决定按钮显示"打开"还是"关闭"
    bool isBound() const;

    /// 获取本机所有网卡的 IP 地址，显示在 UI 的下拉框里供用户选
    static QStringList localAddresses();

signals:
    // ==================== 事件通知信号 ====================

    /// 收到数据了。参数是原始字节，上层决定按文本还是 Hex 显示
    void dataReceived(const QByteArray &data);
    /// 连接建立成功（客户端连上服务器，或服务端接受到客户端）
    void connected();
    /// 连接断开（对方关闭、网络中断、主动关闭都会触发）
    void disconnected();
    /// 发生错误，参数是可读的中文错误描述
    void errorOccurred(const QString &error);
    /// 绑定状态变化，UI 据此刷新状态灯和按钮
    void statusChanged(bool bound);

private slots:
    // ==================== 内部回调：Qt 自动调用 ====================

    /// socket 有数据可读时触发 → readAll() → emit dataReceived
    void onReadyRead();
    /// 对方断开连接时触发 → 清理状态 → emit disconnected
    void onSocketDisconnected();
    /// 连接建立成功时触发 → emit connected
    void onSocketConnected();
    /// socket 出错时触发 → 转成中文 → emit errorOccurred
    void onSocketError(QAbstractSocket::SocketError error);
    /// 服务端模式：有新客户端连进来时触发 → 接受连接 → bindSocket
    void onNewConnection();

private:
    /**
     * 把收到/新建的 socket 接入信号槽体系
     * 客户端模式和服务端模式最终都会走到这里，统一处理，避免代码重复
     */
    void bindSocket(QTcpSocket *socket);

    /**
     * 统一修改绑定状态。
     * 为什么封装成函数？因为每次状态变化都要同时做两件事：
     * 更新 m_bound 变量 + emit statusChanged()，封装后不会漏掉其中一件。
     */
    void setBound(bool bound);

    /// 当前活跃的连接通道（客户端 socket 或服务端接受的 socket）
    QTcpSocket *m_socket = nullptr;
    /// 服务端监听器（只有服务端模式下才有）
    QTcpServer *m_server = nullptr;
    /// 当前模式，默认客户端
    TcpMode m_mode = TcpMode::Client;
    /// 是否已连接/监听。所有状态的"唯一真相来源"
    bool m_bound = false;
};

#endif // TCPBACKEND_H
