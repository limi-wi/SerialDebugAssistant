/**
 * @file    udpbackend.cpp
 * @brief   UDP 后端实现 — QUdpSocket 封装
 *
 * 【UDP 数据报模式】
 *   每个 writeDatagram() 调用 = 一个独立的数据报
 *   数据报有边界：读的时候一次读一个完整包，不会粘连
 *   对比 TCP 流模式：需要自己处理分包/粘包
 *
 * ==================== 小白课堂：这个文件在干什么？ ====================
 *
 *   UDP 比 TCP 简单很多，因为它"不用建立连接"：
 *     - 发送方：喊一嗓子（writeDatagram），不需要对方先应答
 *     - 接收方：绑定一个端口（bind），有人喊话就能听到
 *
 *   本类的工作流程：
 *     绑定端口 bind() → 有数据来 → readyRead 信号 → onReadyRead()
 *     → readDatagram() 读出一个完整数据报 → emit dataReceived()
 *     → UI 显示数据 / Chart 模块拿去画图
 *
 *   发送流程更简单：
 *     UI 调用 writeDatagram(数据, 目标IP, 目标端口) → 直接发出去
 */

#include "udpbackend.h"

// ============================================================================
// 构造函数：创建 UDP socket，并把"有数据到达"信号连到处理函数
// ============================================================================
UdpBackend::UdpBackend(QObject *parent) : QObject(parent)
{
    // 父对象传 this：不用手动 delete，Qt 会自动管理内存
    m_socket = new QUdpSocket(this);

    // readyRead：内核缓冲区里有数据了，Qt 通知我们
    connect(m_socket, &QUdpSocket::readyRead, this, &UdpBackend::onReadyRead);
}

// 析构函数：关掉 socket（close() 里会 emit statusChanged(false)）
UdpBackend::~UdpBackend() { close(); }

// ============================================================================
// bind() — 绑定本地端口，开始监听
//
// 【ShareAddress 参数为什么重要？】
//   默认情况下，一个端口同一时间只能被一个程序占用。
//   加上 ShareAddress 后，其他程序（比如 Wireshark 抓包工具）
//   也可以同时绑定这个端口，方便调试。
//
//   返回 false 的常见原因：端口已被其他程序以独占方式占用。
// ============================================================================
bool UdpBackend::bind(quint16 port)
{
    if (!m_socket->bind(QHostAddress::Any, port, QUdpSocket::ShareAddress))
        return false;
    m_bound = true;
    emit statusChanged(true);  // 通知 UI：状态灯变绿
    return true;
}

// ============================================================================
// close() — 关闭 socket，释放端口
// 注意：即使本来就没绑定，也会 emit statusChanged(false)。
// setBound 的去重逻辑在 UDP 里没有，但 UI 收到相同状态也不会出错
// ============================================================================
void UdpBackend::close()
{
    m_socket->close();
    m_bound = false;
    emit statusChanged(false);
}

// 查询当前是否已绑定
bool UdpBackend::isBound() const { return m_bound; }

// 获取最后一次错误描述（比如端口绑定失败的原因）
QString UdpBackend::errorString() const { return m_socket->errorString(); }

// ============================================================================
// writeDatagram() — 向指定 IP:端口 发送一个 UDP 数据报
//
// 【和 TCP write() 的区别】
//   TCP 需要先建立连接，然后 write(data) 就行（目标已经在连接里了）
//   UDP 没有连接概念，每次发送都要写明"发给谁"（目标 IP + 端口）
//
// 【QHostAddress addr(targetIp)】
//   把字符串形式的 IP（"192.168.1.100"）转成 Qt 的地址对象。
//   如果字符串不是合法 IP，QHostAddress 会是 Null 状态，发送会失败。
// ============================================================================
qint64 UdpBackend::writeDatagram(const QByteArray &data, const QString &targetIp, quint16 targetPort)
{
    QHostAddress addr(targetIp);
    return m_socket->writeDatagram(data, addr, targetPort);
}

// ============================================================================
// onReadyRead() — 收到 UDP 数据报时的处理
//
// 【为什么用 while 循环？】
//   readyRead 信号触发时，内核缓冲区里可能已经攒了好几个数据报。
//   hasPendingDatagrams() 判断是否还有没读的包，循环把所有包一次性读完。
//
// 【readDatagram 的四个参数】
//   1. datagram.data()  — 存放数据的内存地址
//   2. datagram.size()  — 缓冲区大小（先设成包的实际大小，保证不截断）
//   3. &senderAddr      — 输出参数：发送方的 IP（传出）
//   4. &senderPort      — 输出参数：发送方的端口（传出）
//   这样 UI 就能显示"收到来自 192.168.1.5:1234 的数据"
// ============================================================================
void UdpBackend::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        QByteArray datagram;
        // pendingDatagramSize() 返回下一个待读数据报的字节数
        datagram.resize(m_socket->pendingDatagramSize());
        QHostAddress senderAddr;
        quint16 senderPort = 0;

        m_socket->readDatagram(datagram.data(), datagram.size(), &senderAddr, &senderPort);

        // 把数据 + 发送方信息一起转发出去
        emit dataReceived(datagram, senderAddr.toString(), senderPort);
    }
}

// ============================================================================
// localAddresses() — 获取本机 IPv4 地址列表
// 排除回环地址（127.0.0.1），因为那只能自己跟自己通信，Real 场景没用
// ============================================================================
QStringList UdpBackend::localAddresses()
{
    QStringList result;
    for (const QHostAddress &addr : QNetworkInterface::allAddresses()) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback())
            result << addr.toString();
    }
    return result;
}
