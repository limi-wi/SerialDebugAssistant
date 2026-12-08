#include "mqttbackend.h"

#include <QDebug>

// 【集成说明】MQTT 协议后端实现，随 MQTT 工程一起并入 demo 的 Network 层。
// 上层 UI 的 MqttModule 只通过本文件提供的信号/槽工作，协议细节对界面透明。

/**
 * 【小白课堂：匿名 namespace 里的工具函数】
 *   这些函数只在本 .cpp 文件里用，不暴露到头文件。
 *   把它们单独抽出来，handlePacket() 就不用重复写解析逻辑。
 */
namespace {

/**
 * MQTT 的“剩余长度”用可变字节编码（varint）：
 *   - 每个字节低 7 位存数据，最高位（第 8 位）表示“后面还有没有字节”
 *   - 小端顺序：先写低位
 * 例：长度 321 = 0x141
 *   321 % 128 = 65  → 0x41，后面还有 → 0xC1
 *   321 / 128 = 2   → 0x02，结束
 *   最终两个字节：C1 02
 */
QByteArray encodeRemainingLength(int length)
{
    QByteArray out;
    int value = length;
    do {
        unsigned char digit = static_cast<unsigned char>(value % 128);
        value /= 128;
        if (value > 0)
            digit |= 0x80;   // 最高位置 1 = “还有下一个字节”
        out.append(static_cast<char>(digit));
    } while (value > 0);
    return out;
}

/**
 * 解码剩余长度。
 * @param data   接收缓冲区
 * @param value  解码出的长度（输出参数）
 * @param used   消耗了几个字节（输出参数）
 * @return false 表示字节还不够，或者格式不合法
 *
 * 【为什么要输出 used？】
 *   因为后面取报文体时要知道“跳过了几个长度字节”。
 */
/**
 * 【小白重点：offset 参数】
 *   MQTT 报文第 0 字节是“固定头”（比如 CONNACK = 0x20），
 *   剩余长度字段是从第 1 字节开始的！
 *   如果直接从第 0 字节解码，0x20 会被当成长度 32，
 *   程序就会傻等 32 个字节，CONNACK 永远处理不完 → 状态不更新。
 *   这就是“连接上了但按钮不变”的根因。
 */
bool decodeRemainingLength(const QByteArray &data, int offset,
                           int *value, int *used)
{
    int multiplier = 1;
    int length = 0;
    int index = 0;
    unsigned char digit = 0;

    do {
        // MQTT 规定剩余长度最多 4 字节；注意要加上 offset 跳过固定头
        if (offset + index >= data.size() || index >= 4)
            return false;

        digit = static_cast<unsigned char>(data.at(offset + index++));
        length += (digit & 127) * multiplier;
        multiplier *= 128;
    } while (digit & 0x80);

    *value = length;
    *used = index;
    return true;
}

/**
 * MQTT 里的字符串格式：2 字节长度（大端） + UTF-8 内容
 * 例如 "abc" → 00 03 61 62 63
 */
QByteArray encodeMqttString(const QString &text)
{
    const QByteArray utf8 = text.toUtf8();
    QByteArray out;
    // 大端：高字节在前
    out.append(static_cast<char>((utf8.size() >> 8) & 0xFF));
    out.append(static_cast<char>(utf8.size() & 0xFF));
    out.append(utf8);
    return out;
}

/**
 * 反向：从 body 的 offset 位置读出一个 MQTT 字符串。
 * offset 是引用，读完后会自动往后移动，方便连续解析多个字段。
 */
QString readMqttString(const QByteArray &data, int &offset)
{
    if (offset + 2 > data.size())
        return QString();

    const int len = (static_cast<unsigned char>(data.at(offset)) << 8)
                  | static_cast<unsigned char>(data.at(offset + 1));
    offset += 2;

    if (offset + len > data.size())
        return QString();

    const QString result = QString::fromUtf8(data.constData() + offset, len);
    offset += len;
    return result;
}

/** 把 quint16 按大端写成 2 字节，用于报文 ID、KeepAlive 等 */
QByteArray encodeUint16(quint16 value)
{
    QByteArray out;
    out.append(static_cast<char>((value >> 8) & 0xFF));
    out.append(static_cast<char>(value & 0xFF));
    return out;
}

} // namespace

// ============================================================================
// 构造 / 析构
// ============================================================================
MqttBackend::MqttBackend(QObject *parent)
    : QObject(parent)
{
    // QTcpSocket 是“非阻塞”的：connectToHost() 不会卡住界面，
    // 连上之后会发 connected() 信号，我们在槽函数里继续发 MQTT CONNECT。
    m_socket = new QTcpSocket(this);
    m_pingTimer = new QTimer(this);
    m_pingTimer->setInterval(30000);  // 兜底值，连接成功后按 keepAlive 重设

    connect(m_socket, &QAbstractSocket::connected,
            this, &MqttBackend::onSocketConnected);
    connect(m_socket, &QAbstractSocket::disconnected,
            this, &MqttBackend::onSocketDisconnected);
    // 【注释】Qt 5.15 起推荐 errorOccurred；老教程里的 error() 已废弃，会有编译警告
    connect(m_socket, &QAbstractSocket::errorOccurred,
            this, &MqttBackend::onSocketError);
    connect(m_socket, &QAbstractSocket::readyRead,
            this, &MqttBackend::onReadyRead);
    connect(m_pingTimer, &QTimer::timeout,
            this, &MqttBackend::onKeepAlive);
}

MqttBackend::~MqttBackend()
{
    if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->disconnectFromHost();
}

// ============================================================================
// 对外接口：连接 / 断开
// ============================================================================
void MqttBackend::connectToHost(const QString &host, int port,
                                const QString &clientId,
                                const QString &username, const QString &password,
                                int keepAlive, bool cleanSession)
{
    // 上次主动断开后，socket 可能还停留在 ClosingState。
    // 如果这时直接 return，就会出现“断开后再点连接没反应”的问题。
    // abort() 会立刻关闭 socket 并回到 UnconnectedState，保证可以立即重连。
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();

    m_lastError.clear();
    m_buffer.clear();
    m_topics.clear();
    emit topicsChanged();
    m_connected = false;
    m_pendingTopic.clear();
    m_pendingUnsubscribe = false;

    // 保存参数：TCP 连上之后 onSocketConnected() 要用它们拼 CONNECT 报文
    m_clientId = clientId.trimmed();
    if (m_clientId.isEmpty())
        m_clientId = QStringLiteral("QtMqttClient"); // MQTT 要求 clientId 非空

    m_username = username;
    m_password = password;
    m_keepAlive = static_cast<quint16>(qBound(0, keepAlive, 65535));
    m_cleanSession = cleanSession;
    m_nextPacketId = 1;

    m_socket->connectToHost(host, static_cast<quint16>(port));
}

void MqttBackend::disconnectFromHost()
{
    if (!m_connected)
        return;

    // MQTT 约定：礼貌断开要先发 DISCONNECT，再关 TCP
    sendDisconnectPacket();
    m_connected = false;
    m_pingTimer->stop();
    m_socket->disconnectFromHost();
    emit disconnected();
}

// ============================================================================
// 对外接口：订阅 / 发布
// ============================================================================
void MqttBackend::subscribe(const QString &topic, int qos)
{
    if (!m_connected || topic.trimmed().isEmpty())
        return;
    m_pendingTopic = topic.trimmed();
    m_pendingUnsubscribe = false;
    // QML 的 QoS 下拉框有 0/1/2 三档，这里直接交给报文；
    // 本示例只演示 QoS 0/1 的收发，QoS 2 会按协议交互但逻辑从简。
    sendSubscribePacket(m_pendingTopic, qBound(0, qos, 2), false);
}

void MqttBackend::unsubscribe(const QString &topic)
{
    if (!m_connected || topic.trimmed().isEmpty())
        return;
    m_pendingTopic = topic.trimmed();
    m_pendingUnsubscribe = true;
    sendSubscribePacket(m_pendingTopic, 0, true); // 取消订阅不需要 QoS
}

void MqttBackend::publish(const QString &topic, const QString &payload, int qos, bool retain)
{
    if (!m_connected || topic.trimmed().isEmpty())
        return;
    sendPublishPacket(topic.trimmed(), payload, qBound(0, qos, 2), retain);
}

// ============================================================================
// 底层回调：TCP 状态变化
// ============================================================================
void MqttBackend::onSocketConnected()
{
    // 注意：这里只是 TCP 连上了，还没登录 MQTT。
    // MQTT 的登录 = 发一个 CONNECT 报文，等 CONNACK。
    sendConnectPacket();
}

void MqttBackend::onSocketDisconnected()
{
    const bool wasConnected = m_connected;
    m_connected = false;
    m_pingTimer->stop();
    m_buffer.clear();
    m_topics.clear();
    m_pendingTopic.clear();
    emit topicsChanged();

    if (wasConnected)
        emit disconnected();  // 避免重复发：主动断开时上面已经发过了
}

void MqttBackend::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error);
    // errorString() 是人能看懂的描述，如 "Connection refused"
    m_lastError = m_socket->errorString();
    emit connectionError(m_lastError);
}

// ============================================================================
// 底层回调：收到数据
// ============================================================================
void MqttBackend::onReadyRead()
{
    // TCP 是“字节流”，不是“消息流”：
    //   可能一次收到半个报文，也可能一次收到 3 个报文（粘包）。
    // 所以必须先把字节攒到 m_buffer，再按 MQTT 长度字段一条条拆。
    m_buffer.append(m_socket->readAll());

    while (m_buffer.size() >= 2) {
        int length = 0;
        int lengthBytes = 0;

        // 第 1 步：从第 1 个字节开始解“剩余长度”（第 0 字节是固定头，必须跳过）
        if (!decodeRemainingLength(m_buffer, 1, &length, &lengthBytes))
            return;  // 长度字节还没收全，等下次 readyRead

        // 第 2 步：判断整包是否到齐
        // 整包长度 = 1字节固定头 + lengthBytes字节长度字段 + length字节报文体
        const int total = 1 + lengthBytes + length;
        if (m_buffer.size() < total)
            return;  // 报文体没收全，继续等

        // 第 3 步：取出固定头，拆出类型和标志位
        const quint8 first = static_cast<quint8>(m_buffer.at(0));
        const quint8 type = first >> 4;        // 高 4 位 = 报文类型
        const quint8 flags = first & 0x0F;     // 低 4 位 = 标志

        // 第 4 步：取出报文体，并从缓冲区删掉这一整包
        // 报文体起点同样是 1 + lengthBytes，不能少算固定头那 1 字节
        const QByteArray body = m_buffer.mid(1 + lengthBytes, length);
        m_buffer.remove(0, total);

        // 第 5 步：按类型分发处理
        handlePacket(type, flags, body);
    }
}

void MqttBackend::onKeepAlive()
{
    if (m_connected)
        sendPingRequest();
}

// ============================================================================
// 报文发送
// ============================================================================
void MqttBackend::sendPacket(quint8 type, quint8 flags, const QByteArray &body)
{
    // 固定头 = 类型<<4 | 标志，再拼上可变长度编码的剩余长度
    QByteArray packet;
    packet.append(static_cast<char>((type << 4) | (flags & 0x0F)));
    packet.append(encodeRemainingLength(body.size()));
    packet.append(body);

    m_socket->write(packet);
    m_socket->flush();
}

void MqttBackend::sendConnectPacket()
{
    QByteArray body;

    // --- 可变头 ---
    body.append(encodeMqttString(QStringLiteral("MQTT"))); // 协议名
    body.append(static_cast<char>(4));                     // 协议级别：3.1.1 = 4

    // Connect Flags（连接标志字节）：
    //   bit1 = Clean Session，bit6 = Password，bit7 = User Name
    quint8 flags = m_cleanSession ? 0x02 : 0x00;
    if (!m_username.isEmpty()) flags |= 0x80;
    if (!m_password.isEmpty()) flags |= 0x40;
    body.append(static_cast<char>(flags));

    body.append(encodeUint16(m_keepAlive));

    // --- 载荷 ---
    body.append(encodeMqttString(m_clientId));
    if (!m_username.isEmpty()) body.append(encodeMqttString(m_username));
    if (!m_password.isEmpty()) body.append(encodeMqttString(m_password));

    sendPacket(1, 0, body);  // 类型 1 = CONNECT
}

void MqttBackend::sendSubscribePacket(const QString &topic, int qos, bool unsubscribe)
{
    QByteArray body;
    body.append(encodeUint16(m_nextPacketId++)); // 报文 ID，Broker 回 ACK 时会带上
    body.append(encodeMqttString(topic));

    if (!unsubscribe)
        // SUBSCRIBE 的载荷里，每个主题过滤器的最后一个字节是请求的 QoS
        body.append(static_cast<char>(qos));

    // 类型 8 = SUBSCRIBE，类型 10 = UNSUBSCRIBE；两者的标志位都是 0x02
    sendPacket(unsubscribe ? 10 : 8, 0x02, body);
}

void MqttBackend::sendPublishPacket(const QString &topic, const QString &payload, int qos, bool retain)
{
    QByteArray body;
    body.append(encodeMqttString(topic));

    // QoS 1/2 需要在“主题”和“内容”之间插入 2 字节报文 ID
    if (qos > 0)
        body.append(encodeUint16(m_nextPacketId++));

    body.append(payload.toUtf8());

    // PUBLISH 固定头低 4 位：
    //   bit0 = Retain（保留消息）
    //   bit1~2 = QoS
    // 所以标志 = retain?1:0 | (qos << 1)
    const quint8 flags = static_cast<quint8>((retain ? 0x01 : 0x00) | ((qos & 0x03) << 1));
    sendPacket(3, flags, body);
    emit published(topic, payload);
}

void MqttBackend::sendPingRequest()
{
    // PINGREQ 没有报文体，固定头就是 C0 00
    sendPacket(12, 0, QByteArray());
}

void MqttBackend::sendDisconnectPacket()
{
    // DISCONNECT 也没有报文体，固定头 E0 00
    sendPacket(14, 0, QByteArray());
}

// ============================================================================
// 报文处理：Broker → 客户端
// ============================================================================
void MqttBackend::handlePacket(quint8 type, quint8 flags, const QByteArray &body)
{
    switch (type) {
    case 2: { // CONNACK：登录结果
        if (body.size() < 2)
            return;

        const unsigned char returnCode = static_cast<unsigned char>(body.at(1));
        if (returnCode != 0) {
            // 常见返回码：1=协议版本不对 2=clientId 被占用 5=用户名密码错
            m_lastError = QStringLiteral("MQTT 连接被拒绝，返回码: %1").arg(returnCode);
            emit connectionError(m_lastError);
            m_socket->disconnectFromHost();
            return;
        }

        m_connected = true;
        m_buffer.clear();
        // 心跳周期一般取 keepAlive 的一半，留一次重试机会
        m_pingTimer->start(qMax(1000, m_keepAlive * 500));
        emit connected();
        break;
    }

    case 3: { // PUBLISH：收到一条消息
        int offset = 0;
        const QString topic = readMqttString(body, offset);
        const int qos = (flags >> 1) & 0x03;

        // QoS 1/2 的报文带 packetId，先跳过去
        quint16 packetId = 0;
        if (qos > 0) {
            if (offset + 2 > body.size()) return;
            packetId = static_cast<quint16>(
                (static_cast<unsigned char>(body.at(offset)) << 8)
                | static_cast<unsigned char>(body.at(offset + 1)));
            offset += 2;
        }

        const QString payload = QString::fromUtf8(body.constData() + offset,
                                                   body.size() - offset);
        emit messageReceived(topic, payload);

        // QoS 1 要回 PUBACK；QoS 2 先回 PUBREC，
        // 否则 Broker 会一直重发这条消息
        if (qos == 1)
            sendPacket(4, 0, encodeUint16(packetId)); // 类型 4 = PUBACK
        else if (qos == 2)
            sendPacket(5, 0, encodeUint16(packetId)); // 类型 5 = PUBREC
        break;
    }

    case 4: // PUBACK：我们发的 QoS1 消息被确认了
        break; // 这里只做演示，不维护重发队列

    case 6: // PUBREL：QoS2 的第二步，回 PUBCOMP 完成握手
        if (body.size() >= 2)
            sendPacket(7, 0, body.left(2)); // 类型 7 = PUBCOMP
        break;

    case 9: { // SUBACK：订阅成功
        if (body.size() < 3) return;
        const unsigned char code = static_cast<unsigned char>(body.at(2));
        if (code < 128) {
            if (!m_topics.contains(m_pendingTopic))
                m_topics.append(m_pendingTopic);
            emit topicsChanged();
            emit subscribed(m_pendingTopic);
        } else {
            m_lastError = QStringLiteral("订阅失败: %1").arg(m_pendingTopic);
            emit connectionError(m_lastError);
        }
        break;
    }

    case 11: { // UNSUBACK：取消订阅成功
        m_topics.removeAll(m_pendingTopic);
        emit topicsChanged();
        emit unsubscribed(m_pendingTopic);
        break;
    }

    case 13: // PINGRESP：心跳回应，什么都不用做
        break;

    default:
        qWarning() << "忽略未处理的 MQTT 报文类型:" << type;
        break;
    }
}
