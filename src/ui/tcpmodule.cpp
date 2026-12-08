#include "tcpmodule.h"
#include "thememanager.h"
#include <QQuickWidget>
#include <QQuickItem>
#include <QVBoxLayout>
#include <QDebug>

TcpModule::TcpModule(QWidget *parent)
    : ModuleBase(parent)
{
    m_backend = new TcpBackend(this);

    connect(m_backend, &TcpBackend::statusChanged, this, &TcpModule::statusChanged);
    // ========================================================================
    // 【BUG#3 收不到数据 — 修复点】
    // 原来只有 `connect(m_backend, dataReceived, this, dataReceived)`，
    // 只是把信号转发了出去，没有调用基类的 appendRxData()，
    // 所以数据到了后端，但从来没写进 Receive Area，界面上看起来"收不到"。
    // 对比 Serial/UDP 模块：它们都是连到 appendRxData()。
    // 修复：补上 appendRxData 连接，转发信号保留给外部监听。
    // ========================================================================
    connect(m_backend, &TcpBackend::dataReceived, this, &TcpModule::appendRxData);
    connect(m_backend, &TcpBackend::dataReceived, this, &TcpModule::dataReceived);

    // ✅ 调用界面初始化
    setupQmlUi();
}

TcpModule::~TcpModule() {}

bool TcpModule::open()
{
    if (m_currentMode == 0) return listen(m_lastPort);
    else return connectToHost(m_lastIp, m_lastPort);
}

void TcpModule::close()
{
    if (!m_isOpen) return;
    m_backend->close();
    // [BUG#4修复] 断开后禁用发送按钮、更新状态
    m_isOpen = false;
    m_sendBtn->setEnabled(false);
    if (m_statusLabel) m_statusLabel->setText(tr("● 未连接"));
}

qint64 TcpModule::writeData(const QByteArray &data) { return m_backend->writeData(data); }
void TcpModule::retranslateUi() {}

// ============================================================================
// 【BUG#4 发不了消息 — 修复点】
// QML 的"绑定/连接"调用的是 listen()/connectToHost()，不是基类 open()。
// 而基类构造函数里 m_sendBtn 是禁用的，原代码只有 open() 里启用它——
// QML 从不调 open()，所以连接成功后 Send 按钮一直是灰的，消息发不出去。
// 修复：在 listen()/connectToHost() 成功后启用 Send、置 m_isOpen、更新状态栏。
// ============================================================================
bool TcpModule::listen(int port)
{
    m_currentMode = 0;
    m_lastPort = static_cast<quint16>(port);
    bool ok = m_backend->listen(m_lastPort);
    if (ok) {
        m_isOpen = true;
        m_sendBtn->setEnabled(true);   // [BUG#4修复] 连接成功 → 允许发送
        if (m_statusLabel) m_statusLabel->setText(tr("● 已连接"));
    }
    return ok;
}

bool TcpModule::connectToHost(const QString &ip, int port)
{
    m_currentMode = 1;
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

QStringList TcpModule::localAddresses() { return TcpBackend::localAddresses(); }
bool TcpModule::isBound() const { return m_backend->isBound(); }

void TcpModule::setupQmlUi()
{
    m_quickWidget = new QQuickWidget(this);
    m_quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_quickWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_quickWidget->setFixedHeight(300);

    m_quickWidget->setSource(QUrl("qrc:/qml/TcpUI.qml"));

    if (m_quickWidget->status() == QQuickWidget::Error) {
        for (const auto &err : m_quickWidget->errors())
            qWarning() << "TCP QML Error:" << err.toString();
    }

    QQuickItem *root = m_quickWidget->rootObject();
    if (root) {
        const int qmlHeight = static_cast<int>(root->implicitHeight());
        if (qmlHeight > 0) m_quickWidget->setFixedHeight(qmlHeight);

        root->setProperty("backend", QVariant::fromValue(m_backend));
        root->setProperty("module",  QVariant::fromValue(this));
        root->setProperty("nightMode",
                          ThemeManager::instance()->currentTheme() == ThemeManager::Night);
    }

    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this,
            [this](ThemeManager::Theme t) {
                QQuickItem *r = m_quickWidget->rootObject();
                if (r) r->setProperty("nightMode", t == ThemeManager::Night);
            });

    // 把 QML 面板放进基类 Configuration 组框，组框保持可见
    m_configLayout->addWidget(m_quickWidget);
    m_configGroupBox->setTitle(tr("TCP 配置"));
}
