/**
 * @file    serialbackend.cpp
 * @brief   串口后端实现 — QSerialPort 封装
 *
 * 【信号槽连接模式】
 *   在构造函数中把 QSerialPort 的 Qt 信号连接到本类的槽：
 *     connect(m_serial, &QSerialPort::readyRead, this, &SerialBackend::onReadyRead);
 *   当串口有数据到达时，操作系统通知 Qt → Qt 发射 readyRead → 调用 onReadyRead
 *
 *   这种"事件驱动"模式与传统"轮询"的区别：
 *     ✗ 轮询：while(1) { if (hasData()) read(); sleep(1); }  // 浪费 CPU
 *     ✓ 事件驱动：OS 告诉 Qt，Qt 通知你，你响应                   // 高效
 *
 * ==================== 小白课堂：数据是怎么流起来的？ ====================
 *
 *   收到数据的路径：
 *     设备发来字节 → 操作系统串口缓冲区 → Qt 发射 readyRead
 *     → onReadyRead() → readAll() → emit dataReceived(data)
 *     → MainWindow 连接了这个信号 → ModuleBase::appendRxData() → 显示在接收区
 *     → 同时 ChartModule 也连了 dataReceived → 尝试解析成数字画图
 *
 *   发送数据的路径：
 *     UI 点"发送" → ModuleBase::onSendClicked() → 子类 writeData()
 *     → SerialBackend::write() → m_serial->write() → 设备收到
 */

#include "serialbackend.h"
#include <QSerialPortInfo>

// ============================================================================
// 构造函数：创建 QSerialPort 对象，并连接两个关键信号
//   readyRead      → 有数据可读
//   errorOccurred  → 发生错误
// 注意 errorOccurred 是 Qt 5.15 起的新信号名，老教程里可能叫 error()
// ============================================================================
SerialBackend::SerialBackend(QObject *parent) : QObject(parent)
{
    m_serial = new QSerialPort(this);
    connect(m_serial, &QSerialPort::readyRead, this, &SerialBackend::onReadyRead);
    connect(m_serial, &QSerialPort::errorOccurred, this, &SerialBackend::onSerialError);
}

// 析构函数：确保串口被关闭（端口是独占资源，不关会一直占用）
SerialBackend::~SerialBackend() { close(); }

// ============================================================================
// availablePorts() — 枚举系统所有可用串口
// 静态方法：不需要先创建实例，直接 SerialBackend::availablePorts() 即可
// ============================================================================
QStringList SerialBackend::availablePorts()
{
    QStringList result;
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        // 格式："COM3 - USB Serial Port"
        // portName 是系统给的端口名；description 是设备描述（USB 转串口芯片信息等）
        QString desc = info.portName();
        if (!info.description().isEmpty())
            desc += " - " + info.description();
        result << desc;
    }
    return result;
}

// ============================================================================
// open() — 按参数打开串口
//
// 【参数从哪来？】
//   全部由 UI 层的 SerialModule 传入（下拉框选择 + 用户输入）。
//   Backend 不认识任何 UI 控件，这就是"分层"的好处。
//
// 【为什么要 section(" - ", 0, 0)？】
//   UI 下拉框显示的是 "COM3 - USB Serial Port"，但 setPortName() 只认 "COM3"。
//   section() 按分隔符 " - " 切分，取第 0 段，正好是纯端口名。
//
// 【ReadWrite 是什么意思？】
//   以"可读可写"模式打开。串口是双向的，所以必须两者都要。
// ============================================================================
bool SerialBackend::open(const QString &portName, int baudRate,
                          QSerialPort::DataBits dataBits, QSerialPort::StopBits stopBits,
                          QSerialPort::Parity parity, QSerialPort::FlowControl flow)
{
    // 提取纯端口名（"COM3 - xxx" → "COM3"）
    QString port = portName.section(" - ", 0, 0);
    m_serial->setPortName(port);
    m_serial->setBaudRate(baudRate);
    m_serial->setDataBits(dataBits);
    m_serial->setStopBits(stopBits);
    m_serial->setParity(parity);
    m_serial->setFlowControl(flow);

    // 真正打开端口。返回 false 的常见原因：端口不存在、被其他程序占用
    if (!m_serial->open(QIODevice::ReadWrite)) return false;

    emit statusChanged(true);  // 通知 UI：LED 变绿
    return true;
}

// ============================================================================
// close() — 关闭串口
// 不管原来是不是打开状态，都通知一次"已断开"，保证 UI 状态正确
// ============================================================================
void SerialBackend::close()
{
    if (m_serial->isOpen()) m_serial->close();
    emit statusChanged(false);
}

// 查询串口是否打开
bool SerialBackend::isOpen() const { return m_serial->isOpen(); }

// 写入数据。write() 是异步的：把数据放进 Qt 的发送队列，实际发送由底层完成
// 返回的 qint64 是"成功放入队列的字节数"
qint64 SerialBackend::write(const QByteArray &data) { return m_serial->write(data); }

// 最后一次错误描述
QString SerialBackend::errorString() const { return m_serial->errorString(); }

// ============================================================================
// onReadyRead() — 收到数据
//
// 【readAll() 会读多少？】
//   把当前 Qt 接收缓冲区里的字节一次性全部读出。
//   由于串口是"流"，一次读到的可能是半包、一包、或好几包 —— 上层要自己处理。
//   本程序直接把原始字节转发出去，由 UI 决定按文本还是 Hex 显示。
// ============================================================================
void SerialBackend::onReadyRead()
{
    // readAll() 读取串口缓冲区中的所有数据
    QByteArray data = m_serial->readAll();
    emit dataReceived(data);  // → UI 层的 appendRxData 会自动处理
}

// ============================================================================
// onSerialError() — 串口出错
// 特意忽略 NoError：Qt 在错误清除时也会发这个信号，不算真正的故障
// ============================================================================
void SerialBackend::onSerialError(QSerialPort::SerialPortError error)
{
    if (error != QSerialPort::NoError)
        emit errorOccurred(m_serial->errorString());
}
