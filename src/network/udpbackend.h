/**
 * @file    udpbackend.h
 * @brief   UDP 通信后端 — QUdpSocket 封装（Network 层）
 *
 * ==================== UDP 协议基础知识 ====================
 *
 * 【UDP vs TCP】
 *   UDP：无连接、不可靠、数据报边界保留、低延迟 → 适合实时传感器数据
 *   TCP：面向连接、可靠、流式传输、有握手 → 适合文件传输
 *
 * 【QUdpSocket 关键 API】
 *   bind(port)       — 绑定本地端口（开始监听）
 *   writeDatagram()  — 向目标 IP:Port 发送数据报
 *   readyRead        — 收到数据报时 Qt 发出的信号
 *   readDatagram()   — 读取数据报（同时获取发送方地址）
 *
 * 【信号槽在此类的应用】
 *   同 SerialBackend，信号槽将 UDP 事件转发为 dataReceived/statusChanged 等
 */

#ifndef UDPBACKEND_H
#define UDPBACKEND_H

#include <QObject>
#include <QUdpSocket>
#include <QNetworkInterface>

class UdpBackend : public QObject
{
    Q_OBJECT

public:
    explicit UdpBackend(QObject *parent = nullptr);
    ~UdpBackend() override;

    /// 绑定本地端口（开始监听 UDP 数据报）
    bool bind(quint16 port);
    void close();
    bool isBound() const;

    /// 向目标 IP:Port 发送数据报（支持广播）
    qint64 writeDatagram(const QByteArray &data, const QString &targetIp, quint16 targetPort);

    QString errorString() const;

    /// 获取本机 IP 地址列表（显示在 UI 上）
    static QStringList localAddresses();

signals:
    void dataReceived(const QByteArray &data, const QString &senderIp, quint16 senderPort);
    void statusChanged(bool bound);                ///< 绑定状态变化
    void errorOccurred(const QString &message);    ///< 错误

private slots:
    void onReadyRead();  ///< QUdpSocket::readyRead → 读取数据报 → emit dataReceived

private:
    QUdpSocket *m_socket = nullptr;
    bool m_bound = false;
};

#endif // UDPBACKEND_H
