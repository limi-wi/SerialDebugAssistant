#include "httpbackend.h"
#include <QNetworkRequest>
#include <QDebug>

HttpBackend::HttpBackend(QObject *parent)
    : QObject(parent)
{
    m_manager = new QNetworkAccessManager(this);
    connect(m_manager, &QNetworkAccessManager::finished,
            this, &HttpBackend::onReplyFinished);
}

HttpBackend::~HttpBackend()
{
    if (m_currentReply) {
        m_currentReply->abort();
        m_currentReply->deleteLater();
        m_currentReply = nullptr;
    }
}

void HttpBackend::sendRequest(const QString &method, const QString &url,
                              const QString &body, const QString &headersStr)
{
    if (m_isBusy) {
        qWarning() << "HTTP 请求被忽略：上一个请求还在进行中";
        return;
    }

    m_isBusy = true;
    emit isBusyChanged();

    QNetworkRequest request{QUrl(url)};

    // 解析请求头
    if (!headersStr.trimmed().isEmpty()) {
        for (const QString &line : headersStr.split('\n', Qt::SkipEmptyParts)) {
            int idx = line.indexOf(':');
            if (idx > 0) {
                request.setRawHeader(line.left(idx).trimmed().toUtf8(),
                                     line.mid(idx + 1).trimmed().toUtf8());
            }
        }
    }

    QByteArray bodyData = body.toUtf8();

    if (method.compare("GET", Qt::CaseInsensitive) == 0) {
        m_currentReply = m_manager->get(request);
    } else if (method.compare("POST", Qt::CaseInsensitive) == 0) {
        if (!request.hasRawHeader("Content-Type"))
            request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        m_currentReply = m_manager->post(request, bodyData);
    } else if (method.compare("PUT", Qt::CaseInsensitive) == 0) {
        if (!request.hasRawHeader("Content-Type"))
            request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        m_currentReply = m_manager->put(request, bodyData);
    } else if (method.compare("DELETE", Qt::CaseInsensitive) == 0) {
        m_currentReply = m_manager->deleteResource(request);
    } else {
        qWarning() << "未知 HTTP 方法:" << method;
        m_isBusy = false;
        emit isBusyChanged();
        return;
    }

    // 连接当前 reply 的错误信号（可选，便于调试）
    connect(m_currentReply, &QNetworkReply::errorOccurred,
            this, [](QNetworkReply::NetworkError code){
                qWarning() << "网络错误码:" << code;
            });
}

void HttpBackend::cancelRequest()
{
    if (m_currentReply)
        m_currentReply->abort();
}

void HttpBackend::onReplyFinished(QNetworkReply *reply)
{
    // 不是当前请求，忽略
    if (reply != m_currentReply) {
        reply->deleteLater();
        return;
    }

    m_isBusy = false;
    emit isBusyChanged();

    QVariant codeVar = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    m_statusCode = codeVar.isValid() ? codeVar.toInt() : -1;

    QVariant textVar = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute);
    m_statusText = textVar.isValid() ? textVar.toString() : QString();

    m_responseBody = QString::fromUtf8(reply->readAll());

    QStringList headerList;
    for (const auto &pair : reply->rawHeaderPairs())
        headerList << QString("%1: %2").arg(QString(pair.first), QString(pair.second));
    m_responseHeaders = headerList.join("\n");

    if (reply->error() == QNetworkReply::NoError)
        m_lastError.clear();
    else if (reply->error() != QNetworkReply::OperationCanceledError)
        m_lastError = reply->errorString();
    else
        m_lastError = "请求已取消";

    emit statusCodeChanged();
    emit statusTextChanged();
    emit responseBodyChanged(m_responseBody);
    emit responseHeadersChanged();
    emit lastErrorChanged();
    emit requestFinished();

    reply->deleteLater();
    m_currentReply = nullptr;
}