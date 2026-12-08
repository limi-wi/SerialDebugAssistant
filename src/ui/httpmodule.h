#ifndef HTTPMODULE_H
#define HTTPMODULE_H

#include <QWidget>
#include "modulebase.h"
#include "httpbackend.h"
#include <QQuickWidget>

class HttpModule : public ModuleBase
{
    Q_OBJECT
    // HttpUI.qml 读取的是 module.busy，之前这里暴露的是 isBusy，
    // QML 里 module.busy 一直是 undefined，按钮文字和状态灯自然不会切换。
    Q_PROPERTY(bool busy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY busyChanged)   // 兼容旧调用方
    Q_PROPERTY(bool isReady READ isReady NOTIFY readyChanged)

    // QML 中可编辑的配置字段（需要 WRITE 才能从 QML 反向赋值）
    Q_PROPERTY(int method READ method WRITE setMethod NOTIFY methodChanged)
    Q_PROPERTY(QString url READ url WRITE setUrl NOTIFY urlChanged)
    Q_PROPERTY(QString headers READ headers WRITE setHeaders NOTIFY headersChanged)
    Q_PROPERTY(QString body READ body WRITE setBody NOTIFY bodyChanged)

    Q_PROPERTY(int statusCode READ statusCode NOTIFY statusCodeChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString lastUrl MEMBER m_lastUrl)
    Q_PROPERTY(QString lastMethod MEMBER m_lastMethod)

public:
    explicit HttpModule(QWidget *parent = nullptr);
    ~HttpModule() override;

    bool    open() override { return true; }
    void    close() override;
    qint64  writeData(const QByteArray &data) override { return -1; }
    QString moduleName() const override { return "HTTP"; }

    void    retranslateUi() override;

    bool    isBusy() const;
    bool    isReady() const { return m_isReady; }

    int     method() const { return m_method; }
    QString url() const { return m_url; }
    QString headers() const { return m_headers; }
    QString body() const { return m_body; }

    int     statusCode() const;
    QString statusText() const;

    void setMethod(int index);
    void setUrl(const QString &url);
    void setHeaders(const QString &headers);
    void setBody(const QString &body);

    Q_INVOKABLE void sendRequest(int methodIndex, const QString &url,
                                 const QString &headersStr, const QString &body);
    Q_INVOKABLE void cancelRequest();
    Q_INVOKABLE void saveConfig();
    Q_INVOKABLE void loadConfig();

signals:
    void busyChanged();
    void readyChanged();
    void methodChanged();
    void urlChanged();
    void headersChanged();
    void bodyChanged();
    void statusCodeChanged();
    void statusTextChanged();
    void dataReceived(const QByteArray &data);

private:
    void setupQmlUi();

    HttpBackend  *m_backend = nullptr;
    QQuickWidget *m_quickWidget = nullptr;

    bool m_isReady = true;          // HTTP 无常驻连接，创建后即处于可用状态
    int m_method = 0;               // 0=GET 1=POST 2=PUT 3=DELETE
    QString m_url = "https://httpbin.org/get";
    QString m_headers;
    QString m_body;

    QString m_lastUrl = "http://127.0.0.1:8080/api/data";
    QString m_lastMethod = "GET";
};

inline void HttpModule::retranslateUi() {}

#endif // HTTPMODULE_H
