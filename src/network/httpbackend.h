/**
 * @file    httpbackend.h
 * @brief   HTTP 后端 — 真正负责"发网络请求"的那一层（Network 层）
 *
 * ==================== 小白课堂：这个类在干嘛？ ====================
 *
 * 【为什么要分 Backend 和 Module 两层？】
 *   项目里 HTTP 功能被拆成了两个类：
 *     - HttpModule  （UI 层）：管界面、管 QML 调用、管数据格式化
 *     - HttpBackend （本类）：只管"把请求发出去、把结果收回来"
 *
 *   为什么要拆？想象一下：
 *   如果所有代码都堆在一个类里，类会变得非常臃肿。
 *   拆开后，Backend 不依赖任何界面，以后想做命令行版、服务端版，
 *   直接拿这个 Backend 用就行，这就是"分层"的好处。
 *
 * 【一个类如何被 QML 使用？】
 *   1. 类必须继承 QObject，并在开头写 Q_OBJECT 宏
 *   2. 用 Q_PROPERTY 声明"属性"，QML 里就能用 对象.属性 读写
 *   3. 用 Q_INVOKABLE 标记"方法"，QML 里就能用 对象.方法() 调用
 *   4. 用 signals 声明"信号"，QML 里用 on信号名: {} 监听
 *
 * 【本类的工作流程（记住这条主线）】
 *   QML 点"发送" → HttpModule → sendRequest()
 *   → QNetworkAccessManager 发请求 → 服务器响应
 *   → onReplyFinished() → 更新属性 + 发信号 → QML 界面刷新
 */

#ifndef HTTPBACKEND_H
#define HTTPBACKEND_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStringList>

class HttpBackend : public QObject
{
    Q_OBJECT  // 必须写！有了它，信号槽、Q_PROPERTY、Q_INVOKABLE 才能工作

    // ==================== Q_PROPERTY 属性 ====================
    // 语法：Q_PROPERTY(类型 属性名 READ 读函数 NOTIFY 变化信号)
    // 作用：把 C++ 的变量"暴露"给 QML，QML 里可以直接绑定显示

    /// 是否正在请求中。QML 用它控制按钮文字："发送" / "请求中..."
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY isBusyChanged)
    /// HTTP 状态码，例如 200=成功、404=找不到、500=服务器错误
    Q_PROPERTY(int statusCode READ statusCode NOTIFY statusCodeChanged)
    /// 状态文字，例如 "OK"、"Not Found"（由服务器返回）
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    /// 服务器返回的正文内容
    Q_PROPERTY(QString responseBody READ responseBody NOTIFY responseBodyChanged)
    /// 服务器返回的响应头，例如 "Content-Type: application/json"
    Q_PROPERTY(QString responseHeaders READ responseHeaders NOTIFY responseHeadersChanged)
    /// 最近一次错误信息，例如 "Connection refused"
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    /// 构造函数。parent 传 this 的好处：父对象销毁时会自动销毁子对象（Qt 内存管理）
    explicit HttpBackend(QObject *parent = nullptr);
    ~HttpBackend() override;

    // ==================== 给 QML 调用的方法 ====================
    // Q_INVOKABLE 的作用：普通 C++ 成员函数 QML 看不到，加了这个宏才能被 QML 直接调用

    /**
     * 发送 HTTP 请求
     * @param method    请求方法："GET" / "POST" / "PUT" / "DELETE"（大小写不敏感）
     * @param url       完整网址，必须带 http:// 或 https://
     * @param body      POST/PUT 时发送的请求体（GET/DELETE 会忽略）
     * @param headersStr 请求头字符串，每行一个，格式 "键: 值"，例如：
     *                  Authorization: Bearer abc123
     *                  Content-Type: application/json
     */
    // 统一用 QString method，和 HttpModule 对接
    Q_INVOKABLE void sendRequest(const QString &method, const QString &url,
                                 const QString &body, const QString &headersStr);

    /// 取消当前正在进行的请求（实质是调用 reply->abort()）
    Q_INVOKABLE void cancelRequest();

    // ==================== 属性的 getter ====================
    // Q_PROPERTY 的 READ 指定的函数，必须存在且是 const
    bool isBusy() const { return m_isBusy; }
    int statusCode() const { return m_statusCode; }
    QString statusText() const { return m_statusText; }
    QString responseBody() const { return m_responseBody; }
    QString responseHeaders() const { return m_responseHeaders; }
    QString lastError() const { return m_lastError; }

signals:
    // ==================== 属性变化信号 ====================
    // 每次修改成员变量后，必须 emit 对应信号，QML 绑定才会自动刷新
    void isBusyChanged();
    void statusCodeChanged();
    void statusTextChanged();
    void responseBodyChanged(QString data);
    void responseHeadersChanged();
    void lastErrorChanged();
    /// 一次请求完整结束时发出（无论成功失败），方便上层做"完成后"的逻辑
    void requestFinished();

private slots:
    /// 请求完成时的回调。QNetworkAccessManager 的 finished 信号会传回 reply 对象
    void onReplyFinished(QNetworkReply *reply);

private:
    /// 网络请求管理器。Qt 规定整个程序一个即可，它内部有连接池和线程管理
    QNetworkAccessManager *m_manager = nullptr;

    /// 当前正在处理的请求对象。同一时间只允许一个请求，所以只需要一个指针
    QNetworkReply *m_currentReply = nullptr;

    // ===== 属性对应的实际数据 =====
    bool m_isBusy = false;       ///< true=请求进行中；false=空闲。初始状态当然是空闲
    int m_statusCode = -1;       ///< -1 表示"还没有收到状态码"（比如网络断了）
    QString m_statusText;        ///< 状态文字
    QString m_responseBody;      ///< 响应正文
    QString m_responseHeaders;   ///< 响应头
    QString m_lastError;         ///< 错误描述
};

#endif // HTTPBACKEND_H
