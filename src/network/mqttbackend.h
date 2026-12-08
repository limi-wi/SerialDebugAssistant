#ifndef MQTTBACKEND_H
#define MQTTBACKEND_H

// 【集成说明】本文件来自独立的 MQTT 工程，现并入 demo 的 Network 层。
// 职责不变：只做 MQTT 3.1.1 协议的组包/解包与 TCP 收发，不依赖任何 UI 代码。
// demo 原来的 mqttbackend.h 只是注释掉的空桩，这里用完整实现直接替换。

/**
 * @file    mqttbackend.h
 * @brief   MQTT 3.1.1 通信后端 —— 只负责协议，不碰界面
 *
 * 【小白课堂：什么是“后端”？】
 *   后端 = 不显示界面的那一层。它只做三件事：
 *     1. 用 QTcpSocket 和 Broker（消息服务器）建立 TCP 连接
 *     2. 按 MQTT 协议格式拼报文、发报文
 *     3. 收到报文后解析，并通过 signal（信号）告诉上层“发生了什么”
 *
 * 【为什么要分层？】
 *   UI（QML）只管“长什么样”，后端只管“怎么发数据”。
 *   以后你想换界面，不用动协议代码；想换协议，也不用动界面。
 *   这就是 demo 项目里 App → UI → Network → Core 的分层思想。
 *
 * 【MQTT 报文长什么样？】
 *   每个 MQTT 报文都有三部分：
 *     ┌────────────┬───────────────┬──────────┐
 *     │ 固定头1字节  │ 剩余长度(1~4字节) │ 可变头+载荷 │
 *     └────────────┴───────────────┴──────────┘
 *   固定头高 4 位是“报文类型”，低 4 位是标志位。
 *   例如 CONNECT = 类型1 → 0x10；PUBLISH = 类型3 → 0x30。
 */

#include <QObject>
#include <QTcpSocket>      // TCP 客户端套接字：负责真正的网络收发
#include <QAbstractSocket> // SocketError 等基础枚举
#include <QTimer>          // 定时发送 PINGREQ，保持长连接
#include <QByteArray>
#include <QString>
#include <QStringList>

class MqttBackend : public QObject
{
    Q_OBJECT  // 有这个宏才能用 signals/slots，MOC 才会生成元对象代码

public:
    explicit MqttBackend(QObject *parent = nullptr);
    ~MqttBackend() override;

    // 只读状态查询：QML 不直接访问这个类，而是通过 MqttModule 转发
    bool isConnected() const { return m_connected; }
    QString lastError() const { return m_lastError; }
    QStringList topics() const { return m_topics; }

public slots:
    // QML 的按钮最终会调用到这些函数（由 MqttModule 转调）

    /**
     * 连接 Broker。
     * @param host        Broker 地址，如 127.0.0.1
     * @param port        Broker 端口，默认 1883
     * @param clientId    客户端唯一标识，不能和别的客户端重名
     * @param username    用户名（可为空 = 匿名登录）
     * @param password    密码（可为空）
     * @param keepAlive   心跳周期（秒），0 表示不心跳
     * @param cleanSession true = 清理会话，false = 恢复上次会话
     */
    void connectToHost(const QString &host, int port,
                       const QString &clientId,
                       const QString &username, const QString &password,
                       int keepAlive, bool cleanSession);

    void disconnectFromHost();                                // 主动断开
    void subscribe(const QString &topic, int qos = 0);         // 订阅主题（可指定 QoS）
    void unsubscribe(const QString &topic);                    // 取消订阅
    void publish(const QString &topic, const QString &payload, int qos, bool retain); // 发布消息

signals:
    // 信号 = “我发生了某件事，谁关心谁自己连过来”
    void connected();                                // 收到 CONNACK 且返回码为 0
    void disconnected();                             // TCP 断开
    void connectionError(const QString &error);      // 连接/协议错误
    void subscribed(const QString &topic);           // SUBACK 成功
    void unsubscribed(const QString &topic);         // UNSUBACK 成功
    void published(const QString &topic, const QString &payload); // PUBLISH 已发出（含内容）
    void topicsChanged();                            // 已订阅主题列表变化
    // 收到别人发的消息：主题 + 内容
    void messageReceived(const QString &topic, const QString &payload);

private slots:
    // 这些是 TCP 套接字和定时器触发的“内部回调”
    void onSocketConnected();    // TCP 三次握手完成 → 立刻发 CONNECT 报文
    void onSocketDisconnected(); // 对端关闭 → 更新状态
    void onSocketError(QAbstractSocket::SocketError error);
    void onReadyRead();          // 收到字节流 → 粘包拆包后逐条处理
    void onKeepAlive();          // 定时器到点 → 发 PINGREQ

private:
    // ---- 报文拼装/解析工具函数 ----
    void sendConnectPacket();    // 组装 CONNECT 报文
    void sendSubscribePacket(const QString &topic, int qos, bool unsubscribe);
    void sendPublishPacket(const QString &topic, const QString &payload, int qos, bool retain);
    void sendPingRequest();
    void sendDisconnectPacket();
    void sendPacket(quint8 type, quint8 flags, const QByteArray &body); // 加固定头
    void handlePacket(quint8 type, quint8 flags, const QByteArray &body); // 分发处理

    QTcpSocket *m_socket = nullptr;   // TCP 连接对象
    QTimer *m_pingTimer = nullptr;    // 心跳定时器

    QByteArray m_buffer;              // 接收缓冲区：TCP 是字节流，可能粘包/半包
    bool m_connected = false;         // MQTT 层是否已连接（区别于 TCP 层）
    QString m_lastError;

    // 连接参数：connectToHost() 时保存下来，onSocketConnected() 时用
    QString m_clientId;
    QString m_username;
    QString m_password;
    quint16 m_keepAlive = 60;
    bool m_cleanSession = true;

    quint16 m_nextPacketId = 1;       // MQTT 报文编号，SUBSCRIBE/PUBLISH QoS1 要用
    QString m_pendingTopic;           // 正在等待 ACK 的主题（简化处理：一次一个）
    bool m_pendingUnsubscribe = false;

    QStringList m_topics;             // 已成功订阅的主题列表
};

#endif // MQTTBACKEND_H
