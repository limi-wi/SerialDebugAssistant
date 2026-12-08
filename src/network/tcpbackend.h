#ifndef TCPBACKEND_H
#define TCPBACKEND_H

#include <QObject>
#include <QTcpSocket>
#include <QTcpServer>
#include <QNetworkInterface>

// 枚举：当前处于哪种模式
enum class TcpMode {
    Client,
    Server
};

class TcpBackend : public QObject
{
    Q_OBJECT

public:
    explicit TcpBackend(QObject *parent = nullptr);
    ~TcpBackend() override;

    // 核心接口
    bool connectToHost(const QString &host, quint16 port);
    bool listen(quint16 port);
    void close();
    qint64 writeData(const QByteArray &data);
    bool isBound() const;

    static QStringList localAddresses();

signals:
    void dataReceived(const QByteArray &data);
    void connected();
    void disconnected();
    void errorOccurred(const QString &error);
    void statusChanged(bool bound);

private slots:
    void onReadyRead();
    void onSocketDisconnected();
    void onSocketConnected();
    void onSocketError(QAbstractSocket::SocketError error);
    void onNewConnection();

private:
    void bindSocket(QTcpSocket *socket);
    void setBound(bool bound);

    QTcpSocket *m_socket = nullptr;   // 当前活跃连接（客户端 socket 或服务端接受的 socket）
    QTcpServer *m_server = nullptr;   // 服务端监听器
    TcpMode m_mode = TcpMode::Client;
    bool m_bound = false;
};

#endif // TCPBACKEND_H
