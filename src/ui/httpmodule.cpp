#include "httpmodule.h"
#include "thememanager.h"
#include "settingsmanager.h"
#include <QVBoxLayout>
#include <QQmlContext>
#include <QQuickItem>
#include <QNetworkInterface>
#include <QDebug>

HttpModule::HttpModule(QWidget *parent)
    : ModuleBase{parent}
{
    m_backend = new HttpBackend(this);

    // 后端 busy 变化直接转发给 QML 的 module.busy，
    // 这样“发送请求”按钮会立刻变成“请求中...”，状态灯也会变色。
    connect(m_backend, &HttpBackend::isBusyChanged,
            this, &HttpModule::busyChanged);
    connect(m_backend, &HttpBackend::statusCodeChanged,
            this, &HttpModule::statusCodeChanged);
    connect(m_backend, &HttpBackend::statusTextChanged,
            this, &HttpModule::statusTextChanged);

    connect(m_backend, &HttpBackend::responseBodyChanged,
            this, [this](const QString &data) {
                appendRxData(data.toUtf8());
            });

    setupQmlUi();
    m_txGroupBox->hide();
}

HttpModule::~HttpModule() = default;

// 【修复】QML 读 module.busy，这里直接取后端状态，避免缓存值不一致
bool HttpModule::isBusy() const
{
    return m_backend && m_backend->isBusy();
}

// 【修复】状态码/文本也直接读后端，配合上面转发的信号供 QML 显示
int HttpModule::statusCode() const
{
    return m_backend ? m_backend->statusCode() : -1;
}

QString HttpModule::statusText() const
{
    return m_backend ? m_backend->statusText() : QString();
}

// 【修复】Q_PROPERTY 的 WRITE 访问器：QML 编辑控件时同步到 C++；
// 值未变化时不发信号，避免与 QML 的 Connections 互相触发形成回环
void HttpModule::setMethod(int index)
{
    if (index < 0 || index > 3 || m_method == index) return;
    m_method = index;
    emit methodChanged();
}

void HttpModule::setUrl(const QString &url)
{
    if (m_url == url) return;
    m_url = url;
    emit urlChanged();
}

void HttpModule::setHeaders(const QString &headers)
{
    if (m_headers == headers) return;
    m_headers = headers;
    emit headersChanged();
}

void HttpModule::setBody(const QString &body)
{
    if (m_body == body) return;
    m_body = body;
    emit bodyChanged();
}

void HttpModule::setupQmlUi()
{
    m_quickWidget = new QQuickWidget(this);
    m_quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_quickWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // 关键：先 setContextProperty，再 setSource
    m_quickWidget->rootContext()->setContextProperty("module", this);
    m_quickWidget->setSource(QUrl("qrc:/qml/HttpUI.qml"));

    // QML 出错时打印，方便排查
    connect(m_quickWidget, &QQuickWidget::statusChanged,
            this, [this](QQuickWidget::Status status){
                if (status == QQuickWidget::Error) {
                    for (const QQmlError &e : m_quickWidget->errors())
                        qWarning() << "QML 错误:" << e.toString();
                }
            });

    m_configLayout->addWidget(m_quickWidget);
    m_configGroupBox->setTitle(tr("HTTP 配置"));
}

// 【修复】m_isReady 初始即为 true，否则 close() 会提前 return，
// 在途 HTTP 请求不会被取消
void HttpModule::close()
{
    if (!m_isReady) return;
    m_isReady = false;
    emit readyChanged();

    // 关闭时取消在途请求
    cancelRequest();

    emit statusChanged(false);
}

void HttpModule::sendRequest(int methodIndex, const QString &url,
                             const QString &headersStr, const QString &body)
{
    QString method;
    switch (methodIndex) {
    case 0: method = "GET";    break;
    case 1: method = "POST";   break;
    case 2: method = "PUT";    break;
    case 3: method = "DELETE"; break;
    default: qWarning() << "未知 methodIndex"; return;
    }

    // 把 QML 当前输入同步到 C++ 属性，保存配置时才能拿到最新值
    setMethod(methodIndex);
    setUrl(url);
    setHeaders(headersStr);
    setBody(body);

    m_lastUrl = url;
    m_lastMethod = method;

    m_backend->sendRequest(method, url, body, headersStr);
}

void HttpModule::cancelRequest()
{
    if (m_backend)
        m_backend->cancelRequest();
}

// 【修复】QML 的“保存配置/加载配置”按钮原先调用两个不存在的方法；
// 这里补上 Q_INVOKABLE 实现，用 SettingsManager 持久化 HTTP 配置
void HttpModule::saveConfig()
{
    SettingsManager *s = SettingsManager::instance();
    s->setValue("Http/Method", m_method);
    s->setValue("Http/Url", m_url);
    s->setValue("Http/Headers", m_headers);
    s->setValue("Http/Body", m_body);
}

void HttpModule::loadConfig()
{
    SettingsManager *s = SettingsManager::instance();
    setMethod(s->value("Http/Method", 0).toInt());
    setUrl(s->value("Http/Url", "https://httpbin.org/get").toString());
    setHeaders(s->value("Http/Headers").toString());
    setBody(s->value("Http/Body").toString());
}
