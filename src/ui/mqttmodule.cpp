#include "mqttmodule.h"

#include "thememanager.h"
#include "languagemanager.h"

#include <QQmlEngine>      // retranslate() 需要完整类型
#include <QSettings>      // 配置持久化：保存/加载连接参数
#include <QDebug>
#include <QDateTime>      // 【图表模块】给转发给 Chart 的消息打时间戳
#include <QVariantMap>    // 【图表模块】结构化数据 {topic, payload, time}
#include <QQuickItem>
#include <QQmlContext>    // setContextProperty：把 C++ 对象暴露给 QML
#include <QQmlError>
#include <QUrl>

/**
 * 【构造函数里做了什么】
 *   1. new 一个 MqttBackend（Network 层），并设为 this 的子对象 → 父对象析构时自动 delete
 *   2. 把后端信号连到本模块的槽 → 后端状态变化能传到 QML 和基类的状态栏
 *   3. 用 QQuickWidget 加载 MQTTUI.qml，并把 this 注册成 QML 里的 module
 *   4. 隐藏基类自带的收发区：MQTT 的收发都在 QML 面板里完成，避免界面重复
 */
MqttModule::MqttModule(QWidget *parent)
    : ModuleBase(parent)
{
    // 【关键】MQTTUI.qml 已并入 udp.qrc（/resources 下统一放 QML）。
    // udp.qrc 位于 UI 静态库中，链接器默认不会把它的资源初始化代码链进
    // 可执行文件，导致运行时报 qrc:/qml/MQTTUI.qml 找不到。
    // Q_INIT_RESOURCE 会强制引用 qInitResources_udp()，把资源真正编译进 App.exe。
    Q_INIT_RESOURCE(udp);

    m_backend = new MqttBackend(this);

    // 后端 → 桥接层：连接状态、错误、订阅结果、收发消息全部接上
    connect(m_backend, &MqttBackend::connected,
            this, &MqttModule::onConnected);
    connect(m_backend, &MqttBackend::disconnected,
            this, &MqttModule::onDisconnected);
    connect(m_backend, &MqttBackend::connectionError,
            this, &MqttModule::onConnectionError);
    connect(m_backend, &MqttBackend::subscribed,
            this, &MqttModule::onSubscribed);
    connect(m_backend, &MqttBackend::unsubscribed,
            this, &MqttModule::onUnsubscribed);
    connect(m_backend, &MqttBackend::published,
            this, &MqttModule::onPublished);
    // 收到别人的消息也要进界面日志，不能漏接
    connect(m_backend, &MqttBackend::messageReceived,
            this, &MqttModule::onMessageReceived);
    // 订阅列表变化必须转发给 QML，否则“已订阅/未订阅”不会刷新
    connect(m_backend, &MqttBackend::topicsChanged,
            this, &MqttModule::topicsChanged);

    setupQmlUi();

    // qsTr() 不会自动跟进 QTranslator，切换语言时须显式让 QML 重新翻译
    connect(LanguageManager::instance(), &LanguageManager::languageChanged,
            this, [this]() {
                if (m_quickWidget->engine()) m_quickWidget->engine()->retranslate();
            });

    // MQTTUI.qml 自带消息输入框和消息记录区，隐藏基类通用收发区，避免重复
    m_rxGroupBox->hide();
    m_txGroupBox->hide();
    m_sendBtn->hide();
    m_clearRxBtn->hide();
    m_clearTxBtn->hide();
    m_statusLabel->setText(tr("● 未连接"));
}

MqttModule::~MqttModule() = default;

// ============================================================================
// ModuleBase 统一接口
// ============================================================================
bool MqttModule::open()
{
    // MQTT 连接是异步的：这里只是用当前配置发起请求，
    // 真正“连上”要等 Broker 的 CONNACK，见 onConnected()
    connectTo(m_host, m_port, m_clientId,
              m_username, m_password, m_keepAlive, m_cleanSession);
    return true;
}

void MqttModule::close()
{
    if (m_backend)
        m_backend->disconnectFromHost();

    m_isOpen = false;
    m_statusLabel->setText(tr("● 未连接"));
    emit statusChanged(false);   // 复用 ModuleBase 的信号，不重复声明
}

qint64 MqttModule::writeData(const QByteArray &data)
{
    // 留作基类/外部统一调用：按当前主题把数据作为 PUBLISH 载荷发出去
    if (!m_backend || !m_backend->isConnected())
        return -1;
    m_backend->publish(m_topic, QString::fromUtf8(data), m_qos, m_retain);
    return data.size();
}

void MqttModule::retranslateUi()
{
    ModuleBase::retranslateUi();
    m_configGroupBox->setTitle(tr("MQTT 配置"));
    m_statusLabel->setText(isConnected() ? tr("● 已连接") : tr("● 未连接"));
}

// ============================================================================
// setter：值没变就不发信号，避免 QML ↔ C++ 双向绑定互相触发形成死循环
// （demo 里的 HttpModule 也用了同样的“幂等保护”写法）
// ============================================================================
void MqttModule::setHost(const QString &host)
{
    if (m_host == host) return;
    m_host = host;
    emit hostChanged();
}

void MqttModule::setPort(int port)
{
    const int valid = qBound(1, port, 65535);
    if (m_port == valid) return;
    m_port = valid;
    emit portChanged();
}

void MqttModule::setClientId(const QString &clientId)
{
    if (m_clientId == clientId) return;
    m_clientId = clientId;
    emit clientIdChanged();
}

void MqttModule::setUsername(const QString &username)
{
    if (m_username == username) return;
    m_username = username;
    emit usernameChanged();
}

void MqttModule::setPassword(const QString &password)
{
    if (m_password == password) return;
    m_password = password;
    emit passwordChanged();
}

void MqttModule::setKeepAlive(int keepAlive)
{
    const int valid = qBound(0, keepAlive, 3600);
    if (m_keepAlive == valid) return;
    m_keepAlive = valid;
    emit keepAliveChanged();
}

void MqttModule::setCleanSession(bool cleanSession)
{
    if (m_cleanSession == cleanSession) return;
    m_cleanSession = cleanSession;
    emit cleanSessionChanged();
}

void MqttModule::setTopic(const QString &topic)
{
    if (m_topic == topic) return;
    m_topic = topic;
    // QML 的 onTopicChanged 会把这个主题同步到订阅框和发布框
    emit topicChanged();
}

void MqttModule::setQos(int qos)
{
    const int valid = qBound(0, qos, 2);
    if (m_qos == valid) return;
    m_qos = valid;
    emit qosChanged();
}

void MqttModule::setRetain(bool retain)
{
    if (m_retain == retain) return;
    m_retain = retain;
    emit retainChanged();
}

// ============================================================================
// QML 按钮 → 桥接层 → 协议后端
// ============================================================================
void MqttModule::connectTo(const QString &host, int port,
                           const QString &clientId,
                           const QString &username, const QString &password,
                           int keepAlive, bool cleanSession)
{
    // 先把 QML 传来的参数写回属性：保存配置时才能存到最新值，
    // QML 的另一处输入框也能借 xxxChanged 信号同步刷新
    setHost(host);
    setPort(port);
    setClientId(clientId);
    setUsername(username);
    setPassword(password);
    setKeepAlive(keepAlive);
    setCleanSession(cleanSession);

    m_lastError.clear();
    emit lastErrorChanged();

    // 每次重新连接清空消息记录，避免和上一次会话混在一起
    m_messages.clear();
    emit messagesChanged();

    // 桥接层自己不碰 socket，只把参数转交给 Network 层
    m_backend->connectToHost(m_host, m_port, m_clientId,
                             m_username, m_password, m_keepAlive, m_cleanSession);
}

void MqttModule::disconnectFromHost()
{
    if (m_backend)
        m_backend->disconnectFromHost();
}

void MqttModule::subscribe(const QString &topic, int qos)
{
    setTopic(topic);
    setQos(qos);
    if (m_backend)
        m_backend->subscribe(topic, qos);
}

void MqttModule::unsubscribe(const QString &topic)
{
    setTopic(topic);
    if (m_backend)
        m_backend->unsubscribe(topic);
}

void MqttModule::publish(const QString &topic, const QString &payload, int qos, bool retain)
{
    setTopic(topic);
    setQos(qos);
    setRetain(retain);
    if (m_backend)
        m_backend->publish(topic, payload, qos, retain);
}

// ============================================================================
// 配置持久化：沿用 MQTT 工程原来的 QSettings 键名，功能不变。
// 它和 demo 的 SettingsManager 使用不同的组织/应用名，互不干扰。
//   Windows → HKEY_CURRENT_USER\Software\SDA_Demo\MQTT
//   Linux   → ~/.config/SDA_Demo/MQTT.conf
// ============================================================================
void MqttModule::saveConfig()
{
    QSettings settings(QStringLiteral("SDA_Demo"), QStringLiteral("MQTT"));
    settings.setValue(QStringLiteral("Host"), m_host);
    settings.setValue(QStringLiteral("Port"), m_port);
    settings.setValue(QStringLiteral("ClientId"), m_clientId);
    settings.setValue(QStringLiteral("Username"), m_username);
    settings.setValue(QStringLiteral("Password"), m_password);
    settings.setValue(QStringLiteral("KeepAlive"), m_keepAlive);
    settings.setValue(QStringLiteral("CleanSession"), m_cleanSession);
    settings.setValue(QStringLiteral("Topic"), m_topic);
    settings.setValue(QStringLiteral("Qos"), m_qos);
    settings.setValue(QStringLiteral("Retain"), m_retain);

    qDebug() << "MQTT 配置已保存";
}

void MqttModule::loadConfig()
{
    QSettings settings(QStringLiteral("SDA_Demo"), QStringLiteral("MQTT"));

    // value(key, 默认值)：第一次运行时没有历史配置，就用当前默认值
    setHost(settings.value(QStringLiteral("Host"), m_host).toString());
    setPort(settings.value(QStringLiteral("Port"), m_port).toInt());
    setClientId(settings.value(QStringLiteral("ClientId"), m_clientId).toString());
    setUsername(settings.value(QStringLiteral("Username"), m_username).toString());
    setPassword(settings.value(QStringLiteral("Password"), m_password).toString());
    setKeepAlive(settings.value(QStringLiteral("KeepAlive"), m_keepAlive).toInt());
    setCleanSession(settings.value(QStringLiteral("CleanSession"), m_cleanSession).toBool());
    setTopic(settings.value(QStringLiteral("Topic"), m_topic).toString());
    setQos(settings.value(QStringLiteral("Qos"), m_qos).toInt());
    setRetain(settings.value(QStringLiteral("Retain"), m_retain).toBool());

    qDebug() << "MQTT 配置已加载";
}

// ============================================================================
// 协议后端信号 → 更新 QML 可见状态 + 基类状态栏
// ============================================================================
void MqttModule::onConnected()
{
    m_isOpen = true;
    m_statusLabel->setText(tr("● 已连接"));
    emit statusChanged(true);
    emit connectedChanged();
}

void MqttModule::onDisconnected()
{
    m_isOpen = false;
    m_statusLabel->setText(tr("● 未连接"));
    emit statusChanged(false);
    emit connectedChanged();
}

void MqttModule::onConnectionError(const QString &error)
{
    if (m_lastError == error) return;
    m_lastError = error;
    emit lastErrorChanged();
}

void MqttModule::onSubscribed(const QString &topic)
{
    qDebug() << "MQTT 订阅成功:" << topic;
    emit topicsChanged();
}

void MqttModule::onUnsubscribed(const QString &topic)
{
    qDebug() << "MQTT 取消订阅:" << topic;
    emit topicsChanged();
}

void MqttModule::onPublished(const QString &topic, const QString &payload)
{
    qDebug() << "MQTT 已发布到:" << topic << "内容:" << payload;
    // Broker 不会把消息自动回显给发布者，所以本地记一条，用户才知道发出去了
    m_messages.append(QStringLiteral("[发送] %1: %2").arg(topic, payload));
    emit messagesChanged();
}

void MqttModule::onMessageReceived(const QString &topic, const QString &payload)
{
    qDebug() << "MQTT 收到消息:" << topic << payload;
    m_messages.append(QStringLiteral("[接收] %1: %2").arg(topic, payload));
    emit messagesChanged();

    // 【图表模块·资料 3.7.2】除了基类的 dataReceived，再发一份带 Topic 的结构化数据。
    // MainWindow 把它接到 ChartModule::feedData(QVariantMap)，
    // Chart 就按 topic 建系列（sensors/data、sensors/temp 各一条曲线）。
    QVariantMap chartData;
    chartData.insert(QStringLiteral("topic"), topic);
    chartData.insert(QStringLiteral("payload"), payload.toUtf8());
    chartData.insert(QStringLiteral("time"),
                     QDateTime::currentDateTime().toSecsSinceEpoch());
    emit forwardToChart(chartData);
}

// ============================================================================
// QML 界面装配：和 demo 里 HttpModule 的写法保持一致
// ============================================================================
void MqttModule::setupQmlUi()
{
    m_quickWidget = new QQuickWidget(this);
    m_quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_quickWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // 给一个最小高度，保证配置区和消息记录区都完整可见
    m_quickWidget->setMinimumHeight(430);

    // 关键顺序：先注册 module，再加载 QML。
    // 反过来的话 QML 的 Component.onCompleted 执行时 module 还不存在。
    m_quickWidget->rootContext()->setContextProperty("module", this);

    // QML 有语法/绑定错误时打印到“应用程序输出”，便于排查
    // 注意：connect 要放在 setSource 之前，否则同步发出的状态变化会漏掉
    connect(m_quickWidget, &QQuickWidget::statusChanged,
            this, [this](QQuickWidget::Status status) {
                if (status == QQuickWidget::Error) {
                    for (const QQmlError &error : m_quickWidget->errors())
                        qWarning() << "MQTT QML 错误:" << error.toString();
                }
            });

    // 先注册 module，再加载 QML（顺序不能反）
    m_quickWidget->setSource(QUrl("qrc:/qml/MQTTUI.qml"));

    // 夜间模式跟随 demo 的 ThemeManager（MQTTUI.qml 里预留了 nightMode 属性）
    QQuickItem *root = m_quickWidget->rootObject();
    if (root)
        root->setProperty("nightMode",
                          ThemeManager::instance()->currentTheme() == ThemeManager::Night);

    connect(ThemeManager::instance(), &ThemeManager::themeChanged,
            this, [this](ThemeManager::Theme theme) {
                QQuickItem *r = m_quickWidget->rootObject();
                if (r)
                    r->setProperty("nightMode", theme == ThemeManager::Night);
            });

    m_configLayout->addWidget(m_quickWidget);
    m_configGroupBox->setTitle(tr("MQTT 配置"));
}
