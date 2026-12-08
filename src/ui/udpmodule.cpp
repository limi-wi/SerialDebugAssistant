/**
 * @file    udpmodule.cpp
 * @brief   UDP 模块实现 — QML + C++ 混合编程
 *
 * ==================== QML/C++ 交互要点 ====================
 *
 * 【QQuickWidget】
 *   QQuickWidget 是一个 QWidget，内部嵌入 QML 引擎。
 *   它让 QML 界面可以放在传统的 QWidget 布局中。
 *
 * 【setResizeMode】
 *   SizeRootObjectToView: QML 根对象拉伸到 Widget 尺寸
 *   SizeViewToRootObject: Widget 跟随 QML 根对象大小
 *
 * 【向 QML 暴露 C++ 对象】
 *   root->setProperty("backend", QVariant::fromValue(m_backend));
 *   root->setProperty("module",  QVariant::fromValue(this));
 *
 *   之后 QML 中可以用:
 *     root.backend.bind(5000)
 *     root.module.close()
 *     root.module.localPort  // 通过 Q_PROPERTY 访问
 *
 * 【对比 SerialModule】
 *   SerialModule: setupConfigUi() 从 .ui 获取控件指针
 *   UdpModule:    setupQmlUi() 加载 QML，通过属性绑定交互
 */
#include "udpmodule.h"
#include "thememanager.h"
#include "settingsmanager.h"
#include <QVBoxLayout>
#include <QQmlContext>
#include <QQuickItem>
#include <QNetworkInterface>

UdpModule::UdpModule(QWidget *parent) : ModuleBase(parent)
{
    Q_INIT_RESOURCE(udp);  // 注册 udp.qrc 中的 QML 资源

    m_backend = new UdpBackend(this);

    // 隐藏 ModuleBase 的配置区（改用 QML 配置面板）
    m_configGroupBox->hide();

    // 加载 QML 配置界面
    setupQmlUi();

    // Backend 信号连接
    connect(m_backend, &UdpBackend::dataReceived, this, &UdpModule::appendRxData);
    connect(m_backend, &UdpBackend::statusChanged, this, &UdpModule::onStatusChanged);
    connect(m_backend, &UdpBackend::errorOccurred, this, [this](const QString &msg) {
        appendLog(msg, Qt::red);
    });
}

UdpModule::~UdpModule() { if (m_isOpen) close(); }

// ============================================================================
// QML UI 初始化
// ============================================================================
void UdpModule::setupQmlUi()
{
    m_quickWidget = new QQuickWidget(this);
    m_quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_quickWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_quickWidget->setFixedHeight(300);  // 先留足空间，下面按 QML 内容高度再校准

    m_quickWidget->setSource(QUrl("qrc:/qml/UdpUI.qml"));

    // 检查 QML 加载错误
    if (m_quickWidget->status() == QQuickWidget::Error) {
        for (const auto &err : m_quickWidget->errors())
            qWarning() << "UDP QML Error:" << err.toString();
    }

    // ★ 向 QML 暴露 C++ 对象
    QQuickItem *root = m_quickWidget->rootObject();
    if (root) {
        // 按 QML 根对象的实际内容高度调整，避免底部控件被后续区域遮挡
        const int qmlHeight = static_cast<int>(root->implicitHeight());
        if (qmlHeight > 0)
            m_quickWidget->setFixedHeight(qmlHeight);

        root->setProperty("backend", QVariant::fromValue(m_backend));
        root->setProperty("module",  QVariant::fromValue(this));
        root->setProperty("nightMode",
            ThemeManager::instance()->currentTheme() == ThemeManager::Night);
    }

    // 主题切换时同步通知 QML
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this,
        [this](ThemeManager::Theme t) {
        QQuickItem *r = m_quickWidget->rootObject();
        if (r) r->setProperty("nightMode", t == ThemeManager::Night);
    });

    // 将 QQuickWidget 插入 ModuleBase 的配置区位置
    // 使用 insertWidget 放到 m_configGroupBox 前面
    auto *mainLayout = qobject_cast<QVBoxLayout *>(this->layout());
    if (mainLayout) {
        mainLayout->insertWidget(0, m_quickWidget);
    }
}

// ============================================================================
// ModuleBase 纯虚函数实现
// ============================================================================

bool UdpModule::open()
{
    if (m_isOpen) return true;
    if (!m_backend->bind(static_cast<quint16>(m_localPort))) {
        appendLog(tr("UDP bind failed: %1").arg(m_backend->errorString()), Qt::red);
        return false;
    }
    m_isOpen = true;
    m_sendBtn->setEnabled(true);
    appendLog(tr("UDP bound to port %1").arg(m_localPort), QColor("#00AA55"));
    emit statusChanged(true);
    return true;
}

void UdpModule::close()
{
    if (!m_isOpen) return;
    m_backend->close();
    m_isOpen = false;
    m_sendBtn->setEnabled(false);
    appendLog(tr("UDP closed"), QColor("#FF8C00"));
    emit statusChanged(false);
}

qint64 UdpModule::writeData(const QByteArray &data)
{
    return m_backend->writeDatagram(data, m_targetIp, static_cast<quint16>(m_targetPort));
}

// ============================================================================
// Q_INVOKABLE — QML 可调用的方法
// ============================================================================

void UdpModule::openWithParams(int localPort, const QString &targetIp,
                                int targetPort, bool enableBroadcast)
{
    m_localPort  = localPort;
    m_targetIp   = targetIp;
    m_targetPort = targetPort;
    m_broadcast  = enableBroadcast;

    // 广播模式：目标 IP 设为 255.255.255.255
    if (m_broadcast)
        m_targetIp = "255.255.255.255";

    open();
}

void UdpModule::saveConfig(int localPort, const QString &targetIp, int targetPort)
{
    auto *s = SettingsManager::instance();
    s->setValue("Udp/LocalPort", localPort);
    s->setValue("Udp/TargetIP", targetIp);
    s->setValue("Udp/TargetPort", targetPort);
    appendLog(tr("Configuration saved"), QColor("#00AA55"));
}

void UdpModule::loadConfig()
{
    auto *s = SettingsManager::instance();
    int port = s->value("Udp/LocalPort", 5000).toInt();
    QString ip = s->value("Udp/TargetIP", "127.0.0.1").toString();
    int target = s->value("Udp/TargetPort", 5001).toInt();

    m_localPort  = port;
    m_targetIp   = ip;
    m_targetPort = target;

    emit localPortChanged();
    emit targetIpChanged();
    emit targetPortChanged();

    appendLog(tr("Configuration loaded: %1:%2").arg(ip).arg(target), QColor("#0078D4"));
}

QString UdpModule::localAddresses() const
{
    return UdpBackend::localAddresses().join(", ");
}

// ============================================================================
// Q_PROPERTY setter
// ============================================================================

void UdpModule::setLocalPort(int port) { if (m_localPort != port) { m_localPort = port; emit localPortChanged(); } }
void UdpModule::setTargetIp(const QString &ip) { if (m_targetIp != ip) { m_targetIp = ip; emit targetIpChanged(); } }
void UdpModule::setTargetPort(int port) { if (m_targetPort != port) { m_targetPort = port; emit targetPortChanged(); } }
void UdpModule::setBroadcast(bool b) { if (m_broadcast != b) { m_broadcast = b; emit broadcastChanged(); } }

// ============================================================================

void UdpModule::onStatusChanged(bool bound)
{
    if (!bound && m_isOpen) {
        m_isOpen = false;
        m_sendBtn->setEnabled(false);
    }
}

void UdpModule::retranslateUi()
{
    ModuleBase::retranslateUi();
    // QML 中的 qsTr() 会自动响应语言切换，无需手动处理
}
