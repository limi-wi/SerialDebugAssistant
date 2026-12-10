/**
 * @file    httpbackend.cpp
 * @brief   HTTP 后端实现 — 用 QNetworkAccessManager 发请求、收响应
 *
 * ==================== 小白课堂：一次 HTTP 请求的完整旅程 ====================
 *
 *   第 1 步：QML 点按钮 → HttpModule::sendRequest()
 *   第 2 步：本类 sendRequest() 创建 QNetworkRequest（请求对象）
 *   第 3 步：m_manager->get/post/put/deleteResource() 发出请求，
 *           返回一个 QNetworkReply 对象（代表"这次请求的回执"）
 *   第 4 步：Qt 在后台异步等待，程序界面不会卡住（这叫"异步/非阻塞"）
 *   第 5 步：服务器响应后，Qt 自动触发 finished 信号 → onReplyFinished()
 *   第 6 步：从 reply 里读出状态码、响应头、正文，更新属性并发信号
 *   第 7 步：QML 收到信号，界面自动刷新（按钮从"请求中"变回"发送"）
 *
 * 【重点：异步是什么意思？】
 *   请求发出去后函数立刻返回，不会在这里傻等服务器。
 *   等服务器回消息是 Qt 在后台帮忙做的，所以界面不会卡死。
 *   所有"结果处理"都写在 onReplyFinished() 这个回调里。
 */

#include "httpbackend.h"
#include <QNetworkRequest>
#include <QDebug>

// ============================================================================
// 构造函数：创建网络管理器，并把它的 finished 信号连到我们的处理函数
// ============================================================================
HttpBackend::HttpBackend(QObject *parent)
    : QObject(parent)
{
    // QNetworkAccessManager 是 Qt 的网络核心类。
    // 传 this 作为父对象：本类销毁时它会自动被销毁，不用手动 delete
    m_manager = new QNetworkAccessManager(this);

    // 信号槽连接：任何请求完成，都会调用 onReplyFinished()
    // 语法：connect(发送者, 信号, 接收者, 槽函数)
    connect(m_manager, &QNetworkAccessManager::finished,
            this, &HttpBackend::onReplyFinished);
}

// ============================================================================
// 析构函数：如果还有请求没结束，先中止它，避免程序退出时崩溃
// ============================================================================
HttpBackend::~HttpBackend()
{
    if (m_currentReply) {
        m_currentReply->abort();       // 中止网络请求
        m_currentReply->deleteLater(); // 不直接 delete！让 Qt 在事件循环安全时销毁
        m_currentReply = nullptr;      // 指针置空，养成好习惯，防止悬空指针
    }
}

// ============================================================================
// sendRequest() — 发送 HTTP 请求（QML 调用的入口）
//
// 【为什么要判断 m_isBusy？】
//   本类同一时间只支持一个请求（只有一个 m_currentReply 指针）。
//   如果用户在请求还没完成时又点发送，新请求会覆盖旧指针，导致旧请求无法管理。
//   所以直接忽略新请求，并打印警告。
// ============================================================================
void HttpBackend::sendRequest(const QString &method, const QString &url,
                              const QString &body, const QString &headersStr)
{
    if (m_isBusy) {
        qWarning() << "HTTP 请求被忽略：上一个请求还在进行中";
        return;
    }

    // 标记"忙"，并通知 QML（QML 的按钮据此显示"请求中..."）
    m_isBusy = true;
    emit isBusyChanged();

    // QUrl 会解析网址字符串，提取出协议、主机、路径等信息
    QNetworkRequest request{QUrl(url)};

    // ------------------------------------------------------------------
    // 解析用户填写的请求头
    // 用户输入的是多行文本，每行格式 "键: 值"，例如：
    //   Authorization: Bearer abc123
    //   Content-Type: application/json
    // ------------------------------------------------------------------
    if (!headersStr.trimmed().isEmpty()) {
        // split('\n')：按换行拆成多行；Qt::SkipEmptyParts：跳过空行
        for (const QString &line : headersStr.split('\n', Qt::SkipEmptyParts)) {
            // 找冒号位置。"键: 值"里冒号前面是键名，后面是值
            int idx = line.indexOf(':');
            if (idx > 0) {  // idx>0 保证冒号不是第一个字符（键名不能为空）
                // left(idx)：取冒号左边作为键名；mid(idx+1)：取右边作为值
                // setRawHeader：设置原始请求头，toUtf8() 转成网络传输用的字节
                request.setRawHeader(line.left(idx).trimmed().toUtf8(),
                                     line.mid(idx + 1).trimmed().toUtf8());
            }
        }
    }

    // 请求体：用户输入的文本转成 UTF-8 字节。
    // 网络传输的本质就是字节流，QString 必须先转成 QByteArray
    QByteArray bodyData = body.toUtf8();

    // ------------------------------------------------------------------
    // 根据 HTTP 方法调用不同的 Qt API
    // compare(..., Qt::CaseInsensitive)：忽略大小写比较，
    // 所以用户填 "get"、"GET"、"Get" 都能识别
    // ------------------------------------------------------------------
    if (method.compare("GET", Qt::CaseInsensitive) == 0) {
        // GET：查询数据，参数一般写在 URL 里，没有请求体
        m_currentReply = m_manager->get(request);
    } else if (method.compare("POST", Qt::CaseInsensitive) == 0) {
        // POST：提交数据（比如登录、上传），有请求体
        // 如果用户没填 Content-Type，默认帮他填 application/json
        if (!request.hasRawHeader("Content-Type"))
            request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        m_currentReply = m_manager->post(request, bodyData);
    } else if (method.compare("PUT", Qt::CaseInsensitive) == 0) {
        // PUT：更新资源，也有请求体
        if (!request.hasRawHeader("Content-Type"))
            request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        m_currentReply = m_manager->put(request, bodyData);
    } else if (method.compare("DELETE", Qt::CaseInsensitive) == 0) {
        // DELETE：删除资源，通常没有请求体
        m_currentReply = m_manager->deleteResource(request);
    } else {
        // 用户填了不支持的方法：打印警告，并把"忙"状态恢复
        qWarning() << "未知 HTTP 方法:" << method;
        m_isBusy = false;
        emit isBusyChanged();
        return;
    }

    // 连接当前 reply 的错误信号（可选，便于调试）
    // 这里的 [](参数){...} 是 Lambda 表达式 —— 一个"临时小函数"，
    // 信号触发时直接执行它。只打印日志，不处理业务逻辑。
    connect(m_currentReply, &QNetworkReply::errorOccurred,
            this, [](QNetworkReply::NetworkError code){
                qWarning() << "网络错误码:" << code;
            });
}

// ============================================================================
// cancelRequest() — 取消请求
// abort() 会让当前请求立即结束，并触发 finished 信号，
// 所以后续清理工作依然在 onReplyFinished() 里统一完成
// ============================================================================
void HttpBackend::cancelRequest()
{
    if (m_currentReply)
        m_currentReply->abort();
}

// ============================================================================
// onReplyFinished() — 请求完成后的统一处理（成功、失败、取消都会走这里）
//
// 这个函数是整个类最核心的地方，按顺序做了 6 件事：
//   1. 确认是不是当前请求（防止旧请求的回执干扰）
//   2. 解除"忙"状态
//   3. 提取状态码和状态文字
//   4. 读取响应正文和响应头
//   5. 判断错误类型，记录错误信息
//   6. 发出所有变化信号，通知 QML 刷新界面
// ============================================================================
void HttpBackend::onReplyFinished(QNetworkReply *reply)
{
    // 第 1 步：不是当前请求，忽略。
    // 为什么会出现这种情况？用户取消后又发新请求，旧请求的 finished 才姗姗来迟。
    // 不判断的话，旧结果会覆盖新结果，界面显示错乱。
    if (reply != m_currentReply) {
        reply->deleteLater();
        return;
    }

    // 第 2 步：请求结束，解除忙碌状态 → QML 按钮恢复"发送"
    m_isBusy = false;
    emit isBusyChanged();

    // 第 3 步：状态码存在 reply 的"属性"里，例如 200、404、500
    // attribute() 返回 QVariant（万能盒子），要用 isValid() 判断有没有值
    QVariant codeVar = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    m_statusCode = codeVar.isValid() ? codeVar.toInt() : -1;

    // 状态文字，例如 "OK"、"Not Found"
    QVariant textVar = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute);
    m_statusText = textVar.isValid() ? textVar.toString() : QString();

    // 第 4 步：readAll() 一次性读出所有响应正文，并转成 QString
    m_responseBody = QString::fromUtf8(reply->readAll());

    // 响应头：rawHeaderPairs() 返回一堆"键-值"对，拼成多行字符串方便显示
    QStringList headerList;
    for (const auto &pair : reply->rawHeaderPairs())
        headerList << QString("%1: %2").arg(QString(pair.first), QString(pair.second));
    m_responseHeaders = headerList.join("\n");

    // 第 5 步：错误处理。分三种情况：
    //   a) 没有错误 → 清空上次留下的错误信息
    //   b) 用户主动取消 → 显示"请求已取消"（这不算真正的故障）
    //   c) 其他错误（断网、超时、DNS 失败等）→ 显示 Qt 给出的错误描述
    if (reply->error() == QNetworkReply::NoError)
        m_lastError.clear();
    else if (reply->error() != QNetworkReply::OperationCanceledError)
        m_lastError = reply->errorString();
    else
        m_lastError = "请求已取消";

    // 第 6 步：把所有变化通知出去。
    // 每个 emit 对应一个 Q_PROPERTY 的 NOTIFY 信号，QML 绑定会自动更新
    emit statusCodeChanged();
    emit statusTextChanged();
    emit responseBodyChanged(m_responseBody);
    emit responseHeadersChanged();
    emit lastErrorChanged();
    emit requestFinished();

    // reply 用完必须释放，否则内存泄漏。
    // 用 deleteLater() 而不是 delete：Qt 会在事件循环安全时机销毁，
    // 避免"正在处理信号时对象被删掉"导致崩溃
    reply->deleteLater();
    m_currentReply = nullptr;  // 清空指针，表示当前没有请求
}
