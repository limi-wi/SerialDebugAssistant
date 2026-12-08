/**
 * @file    udpbackend.cpp
 * @brief   UDP 后端实现 — QUdpSocket 封装
 *
 * 【UDP 数据报模式】
 *   每个 writeDatagram() 调用 = 一个独立的数据报
 *   数据报有边界：读的时候一次读一个完整包，不会粘连
 *   对比 TCP 流模式：需要自己处理分包/粘包
 */
#include "udpbackend.h"

UdpBackend::UdpBackend(QObject *parent) : QObject(parent)
{
    m_socket = new QUdpSocket(this);
    connect(m_socket, &QUdpSocket::readyRead, this, &UdpBackend::onReadyRead);
}

UdpBackend::~UdpBackend() { close(); }

// ==================== 绑定端口 ====================
// ShareAddress 允许其他程序也绑定同一端口（如 WireShark 同时监听）
bool UdpBackend::bind(quint16 port)
{
    if (!m_socket->bind(QHostAddress::Any, port, QUdpSocket::ShareAddress))
        return false;
    m_bound = true;
    emit statusChanged(true);
    return true;
}

void UdpBackend::close()
{
    m_socket->close();
    m_bound = false;
    emit statusChanged(false);
}

bool UdpBackend::isBound() const { return m_bound; }
QString UdpBackend::errorString() const { return m_socket->errorString(); }

// ==================== 发送数据报 ====================
qint64 UdpBackend::writeDatagram(const QByteArray &data, const QString &targetIp, quint16 targetPort)
{
    QHostAddress addr(targetIp);
    return m_socket->writeDatagram(data, addr, targetPort);
}

// ==================== 接收数据报 ====================
void UdpBackend::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(m_socket->pendingDatagramSize());
        QHostAddress senderAddr;
        quint16 senderPort = 0;

        m_socket->readDatagram(datagram.data(), datagram.size(), &senderAddr, &senderPort);

        emit dataReceived(datagram, senderAddr.toString(), senderPort);
    }
}

QStringList UdpBackend::localAddresses()
{
    QStringList result;
    for (const QHostAddress &addr : QNetworkInterface::allAddresses()) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback())
            result << addr.toString();
    }
    return result;
}
