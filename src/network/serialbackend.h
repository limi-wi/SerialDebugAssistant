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
 *
 * 【四个串口参数，小白必须认识】
 *   波特率(baudRate)：通信速度，常见 9600/115200。两边必须一致！
 *   数据位(dataBits) ：每个字符占几位，通常是 8
 *   停止位(stopBits)：一帧数据结束的标志，通常是 1
 *   校验位(parity)  ：检错方式，None/Even/Odd，通常选 None
 *   流控(flow)      ：硬件/软件流控，一般选 NoFlowControl
 *   任何一个参数不一致，收发都会变成乱码 —— 这是串口调试最常见的坑。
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

    /**
     * 按指定参数打开串口（所有参数从 UI 层传入 = 依赖注入）
     * @param portName  端口名，UI 传过来的是 "COM3 - USB Serial Port" 格式，
     *                  函数内部会截取 " - " 前面的纯端口名
     * @param baudRate  波特率，例如 115200
     * @param dataBits  数据位，QSerialPort::Data8 等
     * @param stopBits  停止位，QSerialPort::OneStop 等
     * @param parity    校验位，QSerialPort::NoParity 等
     * @param flow      流控，QSerialPort::NoFlowControl 等
     * @return 打开成功返回 true；端口被占用或不存在返回 false
     */
    bool open(const QString &portName, int baudRate,
              QSerialPort::DataBits dataBits, QSerialPort::StopBits stopBits,
              QSerialPort::Parity parity, QSerialPort::FlowControl flow);

    /// 关闭串口，释放端口（不关的话别的程序就用不了这个 COM 口）
    void close();

    /// 串口当前是否处于打开状态
    bool isOpen() const;

    /// 向串口写入原始数据，返回实际写入字节数（-1=失败）
    qint64 write(const QByteArray &data);

    /// 返回最后一次错误描述
    QString errorString() const;

signals:
    // ★ 这三个信号是 Backend 与 UI 层的通信接口
    // 信号只负责"通知"，不关心谁在听 —— 这就是"解耦"
    void dataReceived(const QByteArray &data);   ///< 收到数据 → UI 显示
    void statusChanged(bool connected);           ///< 连接状态变化 → LED 指示灯
    void errorOccurred(const QString &message);   ///< 发生错误 → 日志区显示

private slots:
    /// QSerialPort::readyRead → 读数据 → emit dataReceived
    void onReadyRead();

    /// 串口出错时触发。注意 Qt5.15 起 errorOccurred 取代了老的 error 信号
    void onSerialError(QSerialPort::SerialPortError error);

private:
    /// 串口对象指针。所有操作都通过它完成
    QSerialPort *m_serial = nullptr;
};

#endif // SERIALBACKEND_H
