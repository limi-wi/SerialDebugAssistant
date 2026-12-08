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
 */
#include "serialbackend.h"
#include <QSerialPortInfo>

SerialBackend::SerialBackend(QObject *parent) : QObject(parent)
{
    m_serial = new QSerialPort(this);
    connect(m_serial, &QSerialPort::readyRead, this, &SerialBackend::onReadyRead);
    connect(m_serial, &QSerialPort::errorOccurred, this, &SerialBackend::onSerialError);
}

SerialBackend::~SerialBackend() { close(); }

// ==================== 枚举可用串口 ====================
// 静态方法：不需要先创建实例，直接 SerialBackend::availablePorts() 即可
QStringList SerialBackend::availablePorts()
{
    QStringList result;
    for (const QSerialPortInfo &info : QSerialPortInfo::availablePorts()) {
        // 格式："COM3 - USB Serial Port"
        QString desc = info.portName();
        if (!info.description().isEmpty())
            desc += " - " + info.description();
        result << desc;
    }
    return result;
}

// ==================== 打开串口 ====================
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

    if (!m_serial->open(QIODevice::ReadWrite)) return false;

    emit statusChanged(true);
    return true;
}

void SerialBackend::close()
{
    if (m_serial->isOpen()) m_serial->close();
    emit statusChanged(false);
}

bool SerialBackend::isOpen() const { return m_serial->isOpen(); }

qint64 SerialBackend::write(const QByteArray &data) { return m_serial->write(data); }

QString SerialBackend::errorString() const { return m_serial->errorString(); }

// ==================== 数据接收 ====================
void SerialBackend::onReadyRead()
{
    // readAll() 读取串口缓冲区中的所有数据
    QByteArray data = m_serial->readAll();
    emit dataReceived(data);  // → UI 层的 appendRxData 会自动处理
}

void SerialBackend::onSerialError(QSerialPort::SerialPortError error)
{
    if (error != QSerialPort::NoError)
        emit errorOccurred(m_serial->errorString());
}
