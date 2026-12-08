#include "tcpbackend.h"
#include <QHostAddress>
#include <QDebug>

// ============================================================================
// 【BUG#2 解绑卡死/崩溃 — 修复说明】
// 原代码在构造函数里先 new 了一个 QTcpSocket，并把它的 disconnected 信号
// 用 lambda([this]) 连到槽上。服务端接入客户端后 m_socket 被替换为 newClient，
// 而旧 socket 的信号没断干净；解绑时 abort() 触发旧 socket 的 disconnected，
// lambda 访问已经悬空的 m_socket → 状态回环 / 段错误(exit 139)。
// 修复：构造函数不再创建 socket，改为 listen()/connectToHost() 时才 new；
//      清理旧 socket 一律「先 disconnect 信号 → abort → deleteLater」。
// ============================================================================
TcpBackend::TcpBackend(QObject *parent)
    : QObject(parent)
    , m_server(new QTcpServer(this))   // [BUG#2修复] 只创建 server，不再预先创建 socket
{
    connect(m_server, &QTcpServer::newConnection, this, &TcpBackend::onNewConnection);
}

TcpBackend::~TcpBackend()
{
    // 断开所有连接，析构时不再发信号（QObject 正在销毁）
    if (m_socket) {
        disconnect(m_socket, nullptr, this, nullptr);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    if (m_server) {
        m_server->close();
    }
}

// 把一个 socket 的信号绑定到本对象
void TcpBackend::bindSocket(QTcpSocket *socket)
{
    if (!socket) return;
    // [BUG#2修复] 绑定前先断开该 socket 上所有到 this 的旧连接，
    // 防止同一 socket 被重复 setup 时信号触发两次（原来用 lambda 捕获 this，容易重复）
    disconnect(socket, nullptr, this, nullptr);
    connect(socket, &QTcpSocket::readyRead, this, &TcpBackend::onReadyRead);
    connect(socket, &QTcpSocket::connected, this, &TcpBackend::onSocketConnected);
    connect(socket, &QTcpSocket::disconnected, this, &TcpBackend::onSocketDisconnected);
    connect(socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::errorOccurred),
            this, &TcpBackend::onSocketError);
}

// [BUG#2修复] 统一出口：状态没变就不发信号。
// 原代码在多处直接改 m_bound 并 emit statusChanged，
// 解绑时 abort() 触发 disconnected 又改一次 → 状态反复横跳、QML 界面混乱。
void TcpBackend::setBound(bool bound)
{
    if (m_bound == bound) return;   // 关键：去重，避免状态抖动导致重复信号
    m_bound = bound;
    emit statusChanged(bound);
}

bool TcpBackend::connectToHost(const QString &host, quint16 port)
{
    m_mode = TcpMode::Client;
    if (m_server->isListening()) m_server->close();

    // 清理旧连接：先断开信号，再销毁，避免旧的 disconnected 信号误触发
    if (m_socket) {
        disconnect(m_socket, nullptr, this, nullptr);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }

    m_socket = new QTcpSocket(this);
    bindSocket(m_socket);
    m_socket->connectToHost(host, port);
    return m_socket->waitForConnected(3000);
}

bool TcpBackend::listen(quint16 port)
{
    m_mode = TcpMode::Server;
    if (m_server->isListening()) m_server->close();

    // 清理旧连接
    if (m_socket) {
        disconnect(m_socket, nullptr, this, nullptr);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }

    bool ok = m_server->listen(QHostAddress::Any, port);
    if (ok) {
        // 服务端只要监听成功就算"已绑定"，状态灯变绿
        setBound(true);
        qDebug() << "[TCP] 监听端口" << port;
    } else {
        emit errorOccurred(m_server->errorString());
    }
    return ok;
}

// ============================================================================
// 【BUG#2 解绑卡死 — 核心修复点】
// 原代码 close() 里直接 m_socket->abort()，abort 会同步触发 disconnected 信号，
// 其 lambda 里又 emit statusChanged(false) 并访问可能已悬空的 m_socket → 卡死。
// 而且原代码用 if(m_bound) 包住通知，abort 先把 m_bound 置 false 后就不发信号，
// 导致 QML 收不到解绑通知 → 「切走再切回还是没解绑」。
// 修复：① 先 disconnect 信号再 abort；② 无条件 setBound(false) + emit，明确通知 UI。
// ============================================================================
void TcpBackend::close()
{
    if (m_socket) {
        disconnect(m_socket, nullptr, this, nullptr);   // [BUG#2修复] 先断信号
        m_socket->abort();
        m_socket->deleteLater();                        // [BUG#2修复] 安全销毁
        m_socket = nullptr;
    }
    if (m_server && m_server->isListening()) {
        m_server->close();
    }
    // [BUG#2修复] 不再套 if(m_bound)：调用 close 就明确通知 UI 解绑
    setBound(false);
    emit disconnected();
}

qint64 TcpBackend::writeData(const QByteArray &data)
{
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState)
        return m_socket->write(data);
    return -1;
}

bool TcpBackend::isBound() const
{
    return m_bound;
}

QStringList TcpBackend::localAddresses()
{
    QStringList result;
    const auto addrs = QNetworkInterface::allAddresses();
    for (const QHostAddress &addr : addrs) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && addr != QHostAddress::LocalHost)
            result << addr.toString();
    }
    return result;
}

// ==================== 槽 ====================

void TcpBackend::onNewConnection()
{
    QTcpSocket *client = m_server->nextPendingConnection();
    if (!client) return;

    // 单客户端策略：踢掉旧的
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        qDebug() << "[TCP] 新设备接入，断开旧设备";
        disconnect(m_socket, nullptr, this, nullptr);
        m_socket->abort();
        m_socket->deleteLater();
    }

    m_socket = client;
    bindSocket(client);
    setBound(true);
    qDebug() << "[TCP] 新设备接入:" << client->peerAddress().toString();
}

void TcpBackend::onReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (socket) emit dataReceived(socket->readAll());
}

void TcpBackend::onSocketConnected()
{
    setBound(true);
    emit connected();
}

void TcpBackend::onSocketDisconnected()
{
    // [BUG#2修复] 用 sender() 取发信号的 socket，不再用 lambda 捕获悬空指针。
    // 服务端模式：客户端断开不代表解绑（还在监听），保持"已绑定"状态；
    // 客户端模式：断开才是真正解绑。
    if (m_mode == TcpMode::Client) setBound(false);
    emit disconnected();
}

void TcpBackend::onSocketError(QAbstractSocket::SocketError)
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (socket && socket->error() != QAbstractSocket::RemoteHostClosedError)
        emit errorOccurred(socket->errorString());
}
