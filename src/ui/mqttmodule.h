#ifndef MQTTMODULE_H
#define MQTTMODULE_H

/**
 * @file    mqttmodule.h
 * @brief   MQTT 界面模块 —— QML 界面与 MQTT 协议后端之间的桥接层
 *
 * 【集成说明】
 *   本文件来自独立的 MQTT 工程，并入 demo 后做了两点适配，功能保持不变：
 *     1. 基类从 QObject 换成 demo 的 ModuleBase，这样 MQTT 也能作为一个
 *        标准标签页放进主窗口（和其他 Serial/UDP/TCP/HTTP 模块一致）。
 *     2. QML 界面由本模块自己用 QQuickWidget 加载，并把 this 注册为
 *        QML 里的全局变量 module；MQTTUI.qml 一行都不用改。
 *
 * 【桥接层为什么必须存在？】
 *   MQTTUI.qml 只能访问三类 C++ 成员：
 *     1. Q_PROPERTY 声明的属性（module.host / module.connected ...）
 *     2. Q_INVOKABLE 修饰的方法（module.connectTo(...) / publish(...) ...）
 *     3. signal / slot（Connections 里的 onXxxChanged）
 *   下面这些声明就是严格按 MQTTUI.qml 里用到的接口写的，少一个 QML 就会报
 *   "Cannot read property 'xxx' of undefined"。
 *
 * 【分层位置】
 *   App(MainWindow) → UI(MqttModule + MQTTUI.qml) → Network(MqttBackend) → Core(ModuleBase)
 */

#include <QObject>
#include <QString>
#include <QStringList>
#include <QByteArray>

#include "modulebase.h"     // Core 层：统一的模块基类
#include "mqttbackend.h"    // Network 层：MQTT 3.1.1 协议实现
#include <QQuickWidget>     // 在 QWidget 标签页里嵌入 QML 界面
#include <QVariantMap>      // 【图表模块】按 Topic 转发消息给 ChartModule（资料 3.7.2）

class MqttModule : public ModuleBase
{
    Q_OBJECT

    // ---- QML 里可编辑的连接参数（Component.onCompleted / Connections 会读写）----
    // 语法：Q_PROPERTY(类型 名字 READ getter WRITE setter NOTIFY 信号)
    Q_PROPERTY(QString host READ host WRITE setHost NOTIFY hostChanged)
    Q_PROPERTY(int port READ port WRITE setPort NOTIFY portChanged)
    Q_PROPERTY(QString clientId READ clientId WRITE setClientId NOTIFY clientIdChanged)
    Q_PROPERTY(QString username READ username WRITE setUsername NOTIFY usernameChanged)
    Q_PROPERTY(QString password READ password WRITE setPassword NOTIFY passwordChanged)
    Q_PROPERTY(int keepAlive READ keepAlive WRITE setKeepAlive NOTIFY keepAliveChanged)
    Q_PROPERTY(bool cleanSession READ cleanSession WRITE setCleanSession NOTIFY cleanSessionChanged)

    // 订阅区和发布区共用 topic / qos，retain 只在发布时使用
    Q_PROPERTY(QString topic READ topic WRITE setTopic NOTIFY topicChanged)
    Q_PROPERTY(int qos READ qos WRITE setQos NOTIFY qosChanged)
    Q_PROPERTY(bool retain READ retain WRITE setRetain NOTIFY retainChanged)

    // ---- 只读状态属性：QML 绑定后自动刷新 ----
    Q_PROPERTY(bool connected READ isConnected NOTIFY connectedChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QStringList topics READ topics NOTIFY topicsChanged)
    Q_PROPERTY(QStringList messages READ messages NOTIFY messagesChanged)

public:
    explicit MqttModule(QWidget *parent = nullptr);
    ~MqttModule() override;

    // ---- ModuleBase 要求的统一接口 ----
    // open() 是异步发起连接，真正连上要等 CONNACK，所以这里只返回“请求已发出”
    bool open() override;
    void close() override;
    qint64 writeData(const QByteArray &data) override;
    QString moduleName() const override { return QStringLiteral("MQTT"); }
    void retranslateUi() override;

    // ---- getter：QML 读 module.xxx 时调用 ----
    QString host() const { return m_host; }
    int port() const { return m_port; }
    QString clientId() const { return m_clientId; }
    QString username() const { return m_username; }
    QString password() const { return m_password; }
    int keepAlive() const { return m_keepAlive; }
    bool cleanSession() const { return m_cleanSession; }
    QString topic() const { return m_topic; }
    int qos() const { return m_qos; }
    bool retain() const { return m_retain; }

    // 状态直接读后端，保证界面显示的是真实状态而不是缓存副本
    bool isConnected() const { return m_backend && m_backend->isConnected(); }
    QString lastError() const { return m_lastError; }
    QStringList topics() const { return m_backend ? m_backend->topics() : QStringList(); }
    QStringList messages() const { return m_messages; }

    // ---- setter：QML 里 module.host = text 时调用 ----
    void setHost(const QString &host);
    void setPort(int port);
    void setClientId(const QString &clientId);
    void setUsername(const QString &username);
    void setPassword(const QString &password);
    void setKeepAlive(int keepAlive);
    void setCleanSession(bool cleanSession);
    void setTopic(const QString &topic);
    void setQos(int qos);
    void setRetain(bool retain);

    // ---- QML 按钮调用的方法：必须加 Q_INVOKABLE，否则 QML 看不到 ----
    Q_INVOKABLE void connectTo(const QString &host, int port,
                               const QString &clientId,
                               const QString &username, const QString &password,
                               int keepAlive, bool cleanSession);
    Q_INVOKABLE void disconnectFromHost();

    Q_INVOKABLE void subscribe(const QString &topic, int qos = 0);
    Q_INVOKABLE void unsubscribe(const QString &topic);

    Q_INVOKABLE void publish(const QString &topic, const QString &payload,
                             int qos, bool retain);

    // 对应 QML 的“保存配置 / 加载配置”按钮
    Q_INVOKABLE void saveConfig();
    Q_INVOKABLE void loadConfig();

signals:
    // 属性变化通知：QML 的 Connections 和绑定靠这些信号自动刷新
    void hostChanged();
    void portChanged();
    void clientIdChanged();
    void usernameChanged();
    void passwordChanged();
    void keepAliveChanged();
    void cleanSessionChanged();
    void topicChanged();
    void qosChanged();
    void retainChanged();
    void connectedChanged();
    void lastErrorChanged();
    void topicsChanged();
    void messagesChanged();

    // 【图表模块·资料 3.7.2】把收到的 MQTT 消息连同 Topic 一起转发给 ChartModule。
    // 普通 dataReceived(QByteArray) 不带 Topic，所有消息只能画到同一条曲线；
    // 这个信号多带一个 topic 字段，Chart 才能按 Topic 分成不同颜色的曲线。
    void forwardToChart(const QVariantMap &data);

private slots:
    // 后端信号 → 本模块更新状态 / 记录日志，再通知 QML
    void onConnected();
    void onDisconnected();
    void onConnectionError(const QString &error);
    void onSubscribed(const QString &topic);
    void onUnsubscribed(const QString &topic);
    void onPublished(const QString &topic, const QString &payload);
    void onMessageReceived(const QString &topic, const QString &payload);

private:
    void setupQmlUi();   // 创建 QQuickWidget 并加载 MQTTUI.qml

    MqttBackend  *m_backend = nullptr;     // Network 层协议对象（父对象为 this，自动析构）
    QQuickWidget *m_quickWidget = nullptr; // 承载 QML 界面的控件

    // 默认值和 MQTTUI.qml 输入框的初始文字保持一致，避免首次赋值“跳变”
    QString m_host = QStringLiteral("127.0.0.1");
    int m_port = 1883;                                  // MQTT 明文默认端口
    QString m_clientId = QStringLiteral("SDA_Client");
    QString m_username;
    QString m_password;
    int m_keepAlive = 60;
    bool m_cleanSession = true;

    QString m_topic = QStringLiteral("sensors/data");   // 订阅/发布共用默认主题
    int m_qos = 0;                                      // 0=最多一次 1=至少一次 2=恰好一次
    bool m_retain = false;                              // 是否让 Broker 保留最后一条消息

    QString m_lastError;
    QStringList m_messages;   // 界面消息记录：发送 + 接收
};

#endif // MQTTMODULE_H
