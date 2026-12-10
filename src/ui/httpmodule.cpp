/**
 * @file    httpmodule.cpp
 * @brief   HTTP 模块实现 — QML 界面、C++ 适配层、网络后端三者的粘合代码
 *
 * ==================== 小白课堂：这个文件干了哪几件事？ ====================
 *
 *   1. 创建 HttpBackend（真正发请求的底层对象）
 *   2. 把后端的信号"转发"成自己的信号，让 QML 能收到
 *   3. 创建 QQuickWidget 加载 HttpUI.qml，把 this 暴露成 QML 里的 module
 *   4. 提供 Q_INVOKABLE 方法给 QML 按钮调用
 *   5. 保存/加载 HTTP 配置到 SettingsManager
 *
 * 【"转发信号"是什么意思？】
 *   QML 拿不到 backend 对象，只能看到 module。
 *   所以后端状态变化时，module 要跟着发一个信号，QML 才能刷新。
 *   代码写成 connect(m_backend, XXX, this, YYY) 就是转发。
 */

#include "httpmodule.h"
#include "thememanager.h"
#include "settingsmanager.h"
#include "languagemanager.h"
#include <QVBoxLayout>
#include <QQmlContext>
#include <QQmlEngine>      // retranslate() 需要完整类型
#include <QQuickItem>
#include <QNetworkInterface>
#include <QDebug>

// ============================================================================
// 构造函数：创建后端 → 连接信号 → 加载 QML → 隐藏用不到的发送框
// ============================================================================
HttpModule::HttpModule(QWidget *parent)
    : ModuleBase{parent}
{
    // 父对象传 this，析构时自动释放，不用手动 delete
    m_backend = new HttpBackend(this);

    // 【修复】后端 busy 变化直接转发给 QML 的 module.busy，
    // 这样"发送请求"按钮会立刻变成"请求中..."，状态灯也会变色。
    // 这正是之前用户反馈"点击发送不显示请求中"的根因所在：
    // 以前 QML 读 module.busy，但 C++ 暴露的属性叫 isBusy，名字对不上 → undefined。
    connect(m_backend, &HttpBackend::isBusyChanged,
            this, &HttpModule::busyChanged);
    connect(m_backend, &HttpBackend::statusCodeChanged,
            this, &HttpModule::statusCodeChanged);
    connect(m_backend, &HttpBackend::statusTextChanged,
            this, &HttpModule::statusTextChanged);

    // 响应正文到达 → 显示到接收区
    // 这里用 Lambda 而不是普通槽，因为要把 QString 转成 QByteArray
    connect(m_backend, &HttpBackend::responseBodyChanged,
            this, [this](const QString &data) {
                appendRxData(data.toUtf8());  // toUtf8()：QString → 网络原始字节
            });

    setupQmlUi();

    // qsTr() 不会自动跟进 QTranslator，切换语言时须显式让 QML 重新翻译
    connect(LanguageManager::instance(), &LanguageManager::languageChanged,
            this, [this]() {
                if (m_quickWidget->engine()) m_quickWidget->engine()->retranslate();
            });

    // HTTP 请求的参数在 QML 面板里填，基类自带的"发送区"用不上，直接隐藏
    m_txGroupBox->hide();
}

HttpModule::~HttpModule() = default;

// ============================================================================
// 【修复】下面三个 getter 都"直接读后端"，而不是读自己缓存的副本
// 好处：任何时候拿到的都是最新状态，不会出现界面和后端状态不一致
// 三元运算符 m_backend ? A : B：指针非空取 A，否则取 B（防止空指针崩溃）
// ============================================================================

// 【修复】QML 读 module.busy，这里直接取后端状态，避免缓存值不一致
bool HttpModule::isBusy() const
{
    return m_backend && m_backend->isBusy();
}

// 【修复】状态码/文本也直接读后端，配合上面转发的信号供 QML 显示
int HttpModule::statusCode() const
{
    return m_backend ? m_backend->statusCode() : -1;  // -1 = 还没有响应
}

QString HttpModule::statusText() const
{
    return m_backend ? m_backend->statusText() : QString();
}

// ============================================================================
// 属性 setter —— QML 修改配置时调用
//
// 【为什么要判断"值没变就返回"？】
//   如果每次赋值都 emit XXXChanged()，QML 里绑定到这个属性的控件会再次触发写入，
//   形成"你改我、我改你"的死循环。判断相等后直接返回，可以从源头切断回环。
// ============================================================================

// 【修复】Q_PROPERTY 的 WRITE 访问器：QML 编辑控件时同步到 C++；
// 值未变化时不发信号，避免与 QML 的 Connections 互相触发形成回环
void HttpModule::setMethod(int index)
{
    // method 索引范围 0~3，对应 GET/POST/PUT/DELETE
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

// ============================================================================
// setupQmlUi() — 加载 QML 界面，建立 C++ ↔ QML 的桥梁
//
// 【关键顺序：先 setContextProperty，再 setSource】
//   context property 相当于给 QML 世界注入一个全局变量。
//   必须先注册，QML 文件在被加载（setSource）时才能找到这个名字。
//   顺序反了，QML 里 module 就是 undefined。
// ============================================================================
void HttpModule::setupQmlUi()
{
    m_quickWidget = new QQuickWidget(this);
    // SizeRootObjectToView：QML 根对象自动拉伸填满 Widget
    m_quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_quickWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // 关键：先 setContextProperty，再 setSource
    // "module" 是 QML 里访问本对象的名字：module.url / module.sendRequest(...)
    m_quickWidget->rootContext()->setContextProperty("module", this);
    m_quickWidget->setSource(QUrl("qrc:/qml/HttpUI.qml"));

    // QML 出错时打印，方便排查
    // QML 语法错误不会让 C++ 崩溃，只会让界面空白，所以必须主动检查
    connect(m_quickWidget, &QQuickWidget::statusChanged,
            this, [this](QQuickWidget::Status status){
                if (status == QQuickWidget::Error) {
                    for (const QQmlError &e : m_quickWidget->errors())
                        qWarning() << "QML 错误:" << e.toString();
                }
            });

    // 把 QML 面板放进基类的"配置区"组框
    m_configLayout->addWidget(m_quickWidget);
    m_configGroupBox->setTitle(tr("HTTP 配置"));
}

// ============================================================================
// close() — 关闭/离开 HTTP 页面时调用
// 【修复】m_isReady 初始即为 true，否则 close() 会提前 return，
// 在途 HTTP 请求不会被取消
// ============================================================================
void HttpModule::close()
{
    if (!m_isReady) return;
    m_isReady = false;
    emit readyChanged();

    // 关闭时取消在途请求（比如用户发了一半就切到别的页面）
    cancelRequest();

    emit statusChanged(false);
}

// ============================================================================
// sendRequest() — QML"发送请求"按钮的入口
//
// 参数 methodIndex 是下拉框的索引（0~3），需要先翻译成 HTTP 方法字符串，
// 因为底层 HttpBackend 认的是 "GET"/"POST" 这种字符串。
// 然后把 QML 当前的输入同步到 C++ 属性（为了保存配置时能拿到最新值），
// 最后调用 backend 真正发请求。
// ============================================================================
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

    // 记住这次请求的地址和方法
    m_lastUrl = url;
    m_lastMethod = method;

    // 真正发请求（注意参数顺序：method, url, body, headers）
    m_backend->sendRequest(method, url, body, headersStr);
}

// 取消当前请求
void HttpModule::cancelRequest()
{
    if (m_backend)
        m_backend->cancelRequest();
}

// ============================================================================
// saveConfig() / loadConfig() — 把 HTTP 配置持久化到 settings.ini
// 【修复】QML 的"保存配置/加载配置"按钮原先调用两个不存在的方法；
// 这里补上 Q_INVOKABLE 实现，用 SettingsManager 持久化 HTTP 配置
// ============================================================================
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
    // value(key, 默认值)：配置文件里没有该项时用默认值
    setMethod(s->value("Http/Method", 0).toInt());
    setUrl(s->value("Http/Url", "https://httpbin.org/get").toString());
    setHeaders(s->value("Http/Headers").toString());
    setBody(s->value("Http/Body").toString());
}
