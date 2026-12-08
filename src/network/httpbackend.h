#ifndef HTTPBACKEND_H
#define HTTPBACKEND_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStringList>

class HttpBackend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY isBusyChanged)
    Q_PROPERTY(int statusCode READ statusCode NOTIFY statusCodeChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString responseBody READ responseBody NOTIFY responseBodyChanged)
    Q_PROPERTY(QString responseHeaders READ responseHeaders NOTIFY responseHeadersChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit HttpBackend(QObject *parent = nullptr);
    ~HttpBackend() override;

    // 统一用 QString method，和 HttpModule 对接
    Q_INVOKABLE void sendRequest(const QString &method, const QString &url,
                                 const QString &body, const QString &headersStr);
    Q_INVOKABLE void cancelRequest();

    bool isBusy() const { return m_isBusy; }
    int statusCode() const { return m_statusCode; }
    QString statusText() const { return m_statusText; }
    QString responseBody() const { return m_responseBody; }
    QString responseHeaders() const { return m_responseHeaders; }
    QString lastError() const { return m_lastError; }

signals:
    void isBusyChanged();
    void statusCodeChanged();
    void statusTextChanged();
    void responseBodyChanged(QString data);
    void responseHeadersChanged();
    void lastErrorChanged();
    void requestFinished();

private slots:
    void onReplyFinished(QNetworkReply *reply);

private:
    QNetworkAccessManager *m_manager = nullptr;
    QNetworkReply *m_currentReply = nullptr;

    bool m_isBusy = false;
    int m_statusCode = -1;
    QString m_statusText;
    QString m_responseBody;
    QString m_responseHeaders;
    QString m_lastError;
};

#endif // HTTPBACKEND_H