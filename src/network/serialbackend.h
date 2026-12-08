/**
 * @file    serialbackend.h
 * @brief   串口通信后端 — 纯协议逻辑，不依赖任何 UI（Network 层）
 *
 * ==================== 新员工必读 ====================
 *
 * 【为什么需要 Backend？】
 *   通信逻辑和 UI 界面是两件不同的事：
 *     Backend 关心：怎么打开串口、收发数据、处理错误
 *     UI Module 关心：用户点了哪个按钮、数据怎么显示、状态灯
 *   把它们拆开 = "分层架构" = 可单独测试通信逻辑，换 UI 不影响后端
 *
 * 【依赖注入 (Dependency Injection)】
 *   open() 的参数全部从外部传入：
 *     open(portName, baudRate, dataBits, stopBits, parity, flow)
 *   Backend 不关心参数从哪来——下拉框/配置文件/命令行，都可以。
 *   这种"参数从外部传入"的模式让代码可测试、可复用。
 *
 * 【QSerialPort 是 Qt 对操作系统串口 API 的封装】
 *   Windows: 底层调用 CreateFile/ReadFile/WriteFile
 *   Linux:   底层调用 open/read/write + termios
 *   Qt 帮你屏蔽了平台差异，统一成 QSerialPort API
 */

#ifndef SERIALBACKEND_H
#define SERIALBACKEND_H

#include <QObject>
#include <QSerialPort>
#include <QStringList>

class SerialBackend : public QObject
{
    Q_OBJECT

public:
    explicit SerialBackend(QObject *parent = nullptr);
    ~SerialBackend() override;

    /// 枚举系统所有可用串口，返回 "COM3 - USB Serial Port" 格式列表
    static QStringList availablePorts();

    /// 按指定参数打开串口（所有参数从 UI 层传入 = 依赖注入）
    bool open(const QString &portName, int baudRate,
              QSerialPort::DataBits dataBits, QSerialPort::StopBits stopBits,
              QSerialPort::Parity parity, QSerialPort::FlowControl flow);
    void close();
    bool isOpen() const;

    /// 向串口写入原始数据，返回实际写入字节数（-1=失败）
    qint64 write(const QByteArray &data);

    QString errorString() const;

signals:
    // ★ 这三个信号是 Backend 与 UI 层的通信接口
    void dataReceived(const QByteArray &data);   ///< 收到数据 → UI 显示
    void statusChanged(bool connected);           ///< 连接状态变化 → LED
    void errorOccurred(const QString &message);   ///< 发生错误 → 日志

private slots:
    void onReadyRead();   ///< QSerialPort::readyRead → 读数据 → emit dataReceived
    void onSerialError(QSerialPort::SerialPortError error);

private:
    QSerialPort *m_serial = nullptr;
};

#endif // SERIALBACKEND_H
