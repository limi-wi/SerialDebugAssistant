#ifndef TCPMODULE_H
#define TCPMODULE_H

#include <QWidget>
#include "modulebase.h"
#include "tcpbackend.h"
#include <QQuickWidget> // 记得包含

class TcpModule : public ModuleBase
{
    Q_OBJECT

public:
    explicit TcpModule(QWidget *parent = nullptr);
    ~TcpModule() override;

    bool    open() override;
    // ========================================================================
    // 【BUG#1 解绑没反应 — 修复点】
    // 原来这里只是 `void close() override;`，没有 Q_INVOKABLE。
    // QML 的 TcpUI.qml 里点"解绑"调用 module.close()，但 QML 只能调用
    // Q_INVOKABLE 或 slot，普通 C++ 成员函数对 QML 不可见 → 点击无任何反应，
    // 切走再切回状态还是"已绑定"。加上 Q_INVOKABLE 后 QML 才能调到。
    // 对比：绑定用的 listen()/connectToHost() 本来就有 Q_INVOKABLE，所以能绑定。
    // ========================================================================
    Q_INVOKABLE void close() override;
    qint64  writeData(const QByteArray &data) override;
    QString moduleName() const override { return "TCP"; }
    void    retranslateUi() override;

    Q_INVOKABLE bool listen(int port);
    Q_INVOKABLE bool connectToHost(const QString &ip, int port);
    Q_INVOKABLE QStringList localAddresses();
    Q_INVOKABLE bool isBound() const;

signals:
    void statusChanged(bool bound);
    void dataReceived(const QByteArray &data);

private:
    void setupQmlUi();

    TcpBackend *m_backend = nullptr;

    // ✅ 必须加上这一行，告诉编译器这个成员变量存在！
    QQuickWidget *m_quickWidget = nullptr;

    int m_currentMode = 0;
    quint16 m_lastPort = 5000;
    QString m_lastIp = "127.0.0.1";
};

#endif // TCPMODULE_H