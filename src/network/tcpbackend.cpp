/**
 * @file    tcpbackend.cpp
 * @brief   TCP 后端实现 — 客户端/服务端双模式 + 连接生命周期管理
 *
 * ==================== 小白课堂：这个文件最重要的三件事 ====================
 *
 *   1. 【连接管理】怎么建立连接、怎么干净地关闭连接
 *   2. 【信号转发】把 QTcpSocket 的原始信号，转成上层能用的统一信号
 *   3. 【状态去重】状态没变化就不发通知，避免界面"反复横跳"
 *
 * 【为什么要反复强调 close() 的写法？】
 *   因为 TCP 断开时会触发一连串连锁反应：
 *     abort() → disconnected 信号 → 槽函数 → 修改状态 → 发信号给 UI
 *   如果清理顺序不对，就会出现"已经关闭了却还在通知 UI 已连接"的诡异现象。
 *   本文件里所有 close 相关的代码，都遵循同一个口诀：
 *     「先断开信号 → 再 abort → 再 deleteLater → 最后置空指针」
 */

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
//
// 【小白解读】
//   "悬空指针"= 指针指向的对象已经被删除了，指针本身还留着旧地址。
//   再去访问它就像按一个已经拆掉的门铃，程序可能直接崩溃。
//   所以销毁对象后一定要把指针置 nullptr，并且提前断开它的信号。
// ============================================================================
TcpBackend::TcpBackend(QObject *parent)
    : QObject(parent)
    , m_server(new QTcpServer(this))   // [BUG#2修复] 只创建 server，不再预先创建 socket
{
    // 有新客户端连进来 → 调用 onNewConnection()
    connect(m_server, &QTcpServer::newConnection, this, &TcpBackend::onNewConnection);
}

// ============================================================================
// 析构函数：对象销毁前的最后清理
// 此时不能再发信号给外部了，因为本对象正在销毁，信号接收方可能已经不存在
// ============================================================================
TcpBackend::~TcpBackend()
{
    // 断开所有连接，析构时不再发信号（QObject 正在销毁）
    if (m_socket) {
        disconnect(m_socket, nullptr, this, nullptr);  // 切断该 socket 到本对象的所有信号
        m_socket->abort();                             // 立即终止连接
        m_socket->deleteLater();                       // 安全销毁
        m_socket = nullptr;
    }
    if (m_server) {
        m_server->close();  // 停止监听端口
    }
}

// ============================================================================
// bindSocket() — 把一个 socket 的 4 个关键信号接到本类的槽函数上
//
// 【为什么客户端和服务端都要调用这个函数？】
//   因为不管 socket 是怎么来的（主动连别人的 / 被动接受别人的），
//   后续"收数据、断线、出错"的处理方式完全一样。
//   统一走一个函数，就不会出现"客户端能收、服务端收不到"这种遗漏。
//
// 【disconnect(socket, nullptr, this, nullptr) 是什么意思？】
//   断开"这个 socket"发给"这个对象(this)"的所有信号。
//   绑定前先断一次，防止重复绑定导致同一个信号触发两次。
// ============================================================================
void TcpBackend::bindSocket(QTcpSocket *socket)
{
    if (!socket) return;
    // [BUG#2修复] 绑定前先断开该 socket 上所有到 this 的旧连接，
    // 防止同一 socket 被重复 setup 时信号触发两次（原来用 lambda 捕获 this，容易重复）
    disconnect(socket, nullptr, this, nullptr);

    // 有数据到达 → onReadyRead()
    connect(socket, &QTcpSocket::readyRead, this, &TcpBackend::onReadyRead);
    // 连接建立成功 → onSocketConnected()
    connect(socket, &QTcpSocket::connected, this, &TcpBackend::onSocketConnected);
    // 连接断开 → onSocketDisconnected()
    connect(socket, &QTcpSocket::disconnected, this, &TcpBackend::onSocketDisconnected);
    // 发生错误 → onSocketError()
    // 这里用 QOverload 写法，是因为 errorOccurred 有多个重载版本，
    // 必须明确告诉编译器我们要的是"带 SocketError 参数"的那个信号
    connect(socket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::errorOccurred),
            this, &TcpBackend::onSocketError);
}

// ============================================================================
// setBound() — 统一修改"是否已绑定/连接"状态
//
// 【为什么要封装成函数，而不是直接 m_bound = x; emit statusChanged(x);？】
//   因为状态变化可能从很多地方触发：连上、断开、关闭、新客户端接入……
//   如果每处都手写这两行，很容易漏掉其中一个，或者重复发送相同状态。
//   封装后所有状态变更都走这里，而且加了"去重"判断。
// ============================================================================
void TcpBackend::setBound(bool bound)
{
    // [BUG#2修复] 状态没变就不发信号，避免界面状态抖动
    if (m_bound == bound) return;   // 关键：去重，避免状态抖动导致重复信号
    m_bound = bound;
    emit statusChanged(bound);
}

// ============================================================================
// connectToHost() — 客户端模式：主动连接服务器
//
// 【注意 waitForConnected(3000)】
//   它会阻塞最多 3 秒等待连接结果。虽然一般推荐纯异步，
//   但这里用它是为了让 UI 点击"连接"后能立刻拿到成功/失败结果，代码更直观。
//   3 秒超时返回 false，表示连接失败（比如目标不存在、端口没开）。
// ============================================================================
bool TcpBackend::connectToHost(const QString &host, quint16 port)
{
    m_mode = TcpMode::Client;
    // 客户端模式下不需要监听端口。如果之前是服务端模式，先关掉监听器
    if (m_server->isListening()) m_server->close();

    // 清理旧连接：先断开信号，再销毁，避免旧的 disconnected 信号误触发
    if (m_socket) {
        disconnect(m_socket, nullptr, this, nullptr);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }

    // 新建 socket 并绑定信号槽，然后发起连接
    m_socket = new QTcpSocket(this);
    bindSocket(m_socket);
    m_socket->connectToHost(host, port);
    return m_socket->waitForConnected(3000);
}

// ============================================================================
// listen() — 服务端模式：监听本地端口，等待别人来连
//
// 【QHostAddress::Any 是什么意思？】
//   表示监听本机所有网卡（0.0.0.0），不管对方从哪个 IP 进来都能连上。
//   如果只想允许本机访问，可以写 QHostAddress::LocalHost（127.0.0.1）。
// ============================================================================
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

    // listen() 返回 false 的常见原因：端口被占用、权限不足
    bool ok = m_server->listen(QHostAddress::Any, port);
    if (ok) {
        // 服务端只要监听成功就算"已绑定"，状态灯变绿
        // 注意：此时还没有任何客户端连进来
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
//
// 【小白解读：为什么要无条件 emit disconnected()？】
//   用户点了"关闭"，界面必须立刻反映这个操作结果。
//   依赖 socket 自己发信号是不可靠的（可能已经断开了、可能信号被过滤了），
//   所以主动通知一次最稳妥。重复的信号由 setBound 的去重逻辑挡住。
// ============================================================================
void TcpBackend::close()
{
    if (m_socket) {
        disconnect(m_socket, nullptr, this, nullptr);   // [BUG#2修复] 先断信号
        m_socket->abort();                             // 立即中断连接
        m_socket->deleteLater();                       // [BUG#2修复] 安全销毁
        m_socket = nullptr;
    }
    if (m_server && m_server->isListening()) {
        m_server->close();  // 停止监听，释放端口
    }
    // [BUG#2修复] 不再套 if(m_bound)：调用 close 就明确通知 UI 解绑
    setBound(false);
    emit disconnected();
}

// ============================================================================
// writeData() — 发送数据
// 必须先判断 socket 处于 ConnectedState（已连接状态），否则 write 会失败
// 返回 -1 表示失败，上层据此在日志里显示红色"发送失败"
// ============================================================================
qint64 TcpBackend::writeData(const QByteArray &data)
{
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState)
        return m_socket->write(data);
    return -1;
}

// 返回当前绑定状态，供 UI 查询
bool TcpBackend::isBound() const
{
    return m_bound;
}

// ============================================================================
// localAddresses() — 获取本机 IPv4 地址列表（排除 127.0.0.1）
// UI 把它填进"本机地址"下拉框，用户可以选择用哪个网卡监听
// ============================================================================
QStringList TcpBackend::localAddresses()
{
    QStringList result;
    const auto addrs = QNetworkInterface::allAddresses();
    for (const QHostAddress &addr : addrs) {
        // 只要 IPv4，并且跳过本地回环地址（Loopback）
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && addr != QHostAddress::LocalHost)
            result << addr.toString();
    }
    return result;
}

// ==================== 槽函数：Qt 自动调用的事件处理器 ====================

// 服务端模式：有新的客户端连进来了
void TcpBackend::onNewConnection()
{
    // nextPendingConnection() 取出等待队列里的下一个连接
    QTcpSocket *client = m_server->nextPendingConnection();
    if (!client) return;

    // 单客户端策略：本程序只同时服务一个客户端，新设备接入就踢掉旧的
    if (m_socket && m_socket->state() == QAbstractSocket::ConnectedState) {
        qDebug() << "[TCP] 新设备接入，断开旧设备";
        disconnect(m_socket, nullptr, this, nullptr);
        m_socket->abort();
        m_socket->deleteLater();
    }

    // 把新客户端的 socket 当作当前活跃连接
    m_socket = client;
    bindSocket(client);
    setBound(true);
    qDebug() << "[TCP] 新设备接入:" << client->peerAddress().toString();
}

// socket 有数据可读 → 一次性读完 → 转发出去
// sender() 返回"是谁发的这个信号"，这样多个 socket 也能区分来源
void TcpBackend::onReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (socket) emit dataReceived(socket->readAll());
}

// 连接建立成功 → 状态变绿 → 通知上层
void TcpBackend::onSocketConnected()
{
    setBound(true);
    emit connected();
}

// 连接断开
void TcpBackend::onSocketDisconnected()
{
    // [BUG#2修复] 用 sender() 取发信号的 socket，不再用 lambda 捕获悬空指针。
    // 服务端模式：客户端断开不代表解绑（还在监听），保持"已绑定"状态；
    // 客户端模式：断开才是真正解绑。
    if (m_mode == TcpMode::Client) setBound(false);
    emit disconnected();
}

// socket 出错 → 转成字符串通知上层
// 特意忽略 RemoteHostClosedError：对方正常关闭连接不算"错误"，不用弹错误提示
void TcpBackend::onSocketError(QAbstractSocket::SocketError)
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (socket && socket->error() != QAbstractSocket::RemoteHostClosedError)
        emit errorOccurred(socket->errorString());
}
