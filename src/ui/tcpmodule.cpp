/**
 * @file    tcpmodule.cpp
 * @brief   TCP 模块实现 — 修复过 4 个真实 BUG，适合对照学习
 *
 * ==================== 这个文件记录了 4 个典型 BUG ====================
 *
 *   BUG#1：close() 没加 Q_INVOKABLE → QML 调不到 → 解绑没反应
 *   BUG#2：（在 tcpbackend.cpp）socket 清理顺序不对 → 状态抖动/崩溃
 *   BUG#3：收到数据只转发信号，没调 appendRxData → 接收区不显示
 *   BUG#4：QML 从不调用 open() → 发送按钮一直禁用 → 发不了消息
 *
 *   每个修复处都有 【BUG#x修复】 注释，建议对照着读，
 *   理解"为什么这样写"比"写了什么"更重要。
 */

#include "tcpmodule.h"
#include "thememanager.h"
#include <QQuickWidget>
#include <QQuickItem>
#include <QQmlEngine>      // retranslate() 需要完整类型
#include <QVBoxLayout>
#include <QDebug>

// ============================================================================
// 构造函数：创建后端 → 连接信号 → 加载 QML 界面
// ============================================================================
TcpModule::TcpModule(QWidget *parent)
    : ModuleBase(parent)
{
    m_backend = new TcpBackend(this);

    // 后端状态变化 → 本模块状态信号 → UI 状态灯
    connect(m_backend, &TcpBackend::statusChanged, this, &TcpModule::statusChanged);

    // ========================================================================
    // 【BUG#3 收不到数据 — 修复点】
    // 原来只有 `connect(m_backend, dataReceived, this, dataReceived)`，
    // 只是把信号转发了出去，没有调用基类的 appendRxData()，
    // 所以数据到了后端，但从来没写进 Receive Area，界面上看起来"收不到"。
    // 对比 Serial/UDP 模块：它们都是连到 appendRxData()。
    // 修复：补上 appendRxData 连接，转发信号保留给外部监听。
    //
    // 【为什么要连两次？】
    //   appendRxData 负责"显示数据给用户看"；
    //   dataReceived 转发负责"通知其他模块（比如 Chart）也有数据了"。
    //   两件事互不冲突，所以需要两个连接。
    // ========================================================================
    connect(m_backend, &TcpBackend::dataReceived, this, &TcpModule::appendRxData);
    connect(m_backend, &TcpBackend::dataReceived, this, &TcpModule::dataReceived);

    // ✅ 调用界面初始化
    setupQmlUi();
}

TcpModule::~TcpModule() {}

// 基类的 open()：根据当前模式调用服务端监听或客户端连接
bool TcpModule::open()
{
    if (m_currentMode == 0) return listen(m_lastPort);           // 服务端
    else return connectToHost(m_lastIp, m_lastPort);             // 客户端
}

// ============================================================================
// close() — 断开连接（QML 的"解绑"按钮通过 Q_INVOKABLE 调用到这里）
// 【BUG#4修复】断开后必须禁用发送按钮、复位状态，否则会出现
// "已经断开了但还能点发送"的怪现象
// ============================================================================
void TcpModule::close()
{
    if (!m_isOpen) return;
    m_backend->close();
    // [BUG#4修复] 断开后禁用发送按钮、更新状态
    m_isOpen = false;
    m_sendBtn->setEnabled(false);
    if (m_statusLabel) m_statusLabel->setText(tr("● 未连接"));
}

// 发送数据：直接转给 backend，返回值是写入的字节数
qint64 TcpModule::writeData(const QByteArray &data) { return m_backend->writeData(data); }

// 基类自带的接收区/发送区/按钮也是 tr() 文本，必须调基类一起刷新；
// QML 面板的 qsTr 文本则要显式 retranslate() 才会重绘。
void TcpModule::retranslateUi()
{
    ModuleBase::retranslateUi();
    m_configGroupBox->setTitle(tr("TCP 配置"));
    if (m_quickWidget->engine()) m_quickWidget->engine()->retranslate();
}

// ============================================================================
// 【BUG#4 发不了消息 — 修复点】
// QML 的"绑定/连接"调用的是 listen()/connectToHost()，不是基类 open()。
// 而基类构造函数里 m_sendBtn 是禁用的，原代码只有 open() 里启用它——
// QML 从不调 open()，所以连接成功后 Send 按钮一直是灰的，消息发不出去。
// 修复：在 listen()/connectToHost() 成功后启用 Send、置 m_isOpen、更新状态栏。
// ============================================================================

// 服务端：监听端口
bool TcpModule::listen(int port)
{
    m_currentMode = 0;                              // 记录当前是服务端模式
    m_lastPort = static_cast<quint16>(port);        // int → quint16（端口范围 0~65535）
    bool ok = m_backend->listen(m_lastPort);
    if (ok) {
        m_isOpen = true;
        m_sendBtn->setEnabled(true);   // [BUG#4修复] 连接成功 → 允许发送
        if (m_statusLabel) m_statusLabel->setText(tr("● 已连接"));
    }
    return ok;
}

// 客户端：连接远程主机
bool TcpModule::connectToHost(const QString &ip, int port)
{
    m_currentMode = 1;                              // 记录当前是客户端模式
    m_lastIp = ip;
    m_lastPort = static_cast<quint16>(port);
    bool ok = m_backend->connectToHost(m_lastIp, m_lastPort);
    if (ok) {
        m_isOpen = true;
        m_sendBtn->setEnabled(true);   // [BUG#4修复] 连接成功 → 允许发送
        if (m_statusLabel) m_statusLabel->setText(tr("● 已连接"));
    }
    return ok;
}

// 获取本机 IP 列表 / 查询绑定状态：直接转发给 backend
QStringList TcpModule::localAddresses() { return TcpBackend::localAddresses(); }
bool TcpModule::isBound() const { return m_backend->isBound(); }

// ============================================================================
// setupQmlUi() — 加载 TcpUI.qml，并把 C++ 对象注入 QML
//
// 【这里修复过"TCP 不能绑定"的问题】
// TcpUI.qml 里声明了 property QtObject module: null 和 property QtObject backend: null，
// 这两个 QML 属性把 context property 里的同名对象"遮蔽"了 ——
// QML 里的 module 永远是 null，点绑定按钮自然没反应。
// 修复方法：在 QML 根对象创建后，用 root->setProperty 直接把真实对象塞进去。
// 这就是为什么下面要用 setProperty 而不是只靠 setContextProperty。
// ============================================================================
void TcpModule::setupQmlUi()
{
    m_quickWidget = new QQuickWidget(this);
    m_quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_quickWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_quickWidget->setFixedHeight(300);  // 先给个初始高度，下面按 QML 内容校准

    m_quickWidget->setSource(QUrl("qrc:/qml/TcpUI.qml"));

    // QML 加载失败时打印详细错误（语法错、找不到文件等）
    if (m_quickWidget->status() == QQuickWidget::Error) {
        for (const auto &err : m_quickWidget->errors())
            qWarning() << "TCP QML Error:" << err.toString();
    }

    QQuickItem *root = m_quickWidget->rootObject();
    if (root) {
        // 按 QML 根对象的实际内容高度调整，避免底部控件被遮挡
        const int qmlHeight = static_cast<int>(root->implicitHeight());
        if (qmlHeight > 0) m_quickWidget->setFixedHeight(qmlHeight);

        // 【关键修复】直接给 QML 根对象的属性赋值，绕过"属性遮蔽"问题
        root->setProperty("backend", QVariant::fromValue(m_backend));
        root->setProperty("module",  QVariant::fromValue(this));

        // 把当前主题传给 QML（夜间模式用不同的配色）
        root->setProperty("nightMode",
                          ThemeManager::instance()->currentTheme() == ThemeManager::Night);
    }

    // 用户切换主题时，通过 Lambda 通知 QML 更新配色
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this,
            [this](ThemeManager::Theme t) {
                QQuickItem *r = m_quickWidget->rootObject();
                if (r) r->setProperty("nightMode", t == ThemeManager::Night);
            });

    // 把 QML 面板放进基类 Configuration 组框，组框保持可见
    m_configLayout->addWidget(m_quickWidget);
    m_configGroupBox->setTitle(tr("TCP 配置"));
}
