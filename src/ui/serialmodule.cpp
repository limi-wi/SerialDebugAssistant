/**
 * @file    serialmodule.cpp
 * @brief   串口通信模块实现 — UI 配置 + Backend 组装
 *
 * ==================== 新员工代码阅读指南 ====================
 *
 * 【阅读顺序】
 *   1. 构造函数     — Backend 创建 + 信号连接
 *   2. setupConfigUi() — 如何加载 .ui 文件并获取控件指针
 *   3. open()       — 从 UI 控件读取参数 → Backend::open()
 *   4. refreshPortList() — 动态枚举系统串口
 *   5. onScanTimer() — 热插拔检测
 *
 * 【Qt 知识点】
 *   - QUiLoader / ui_xxx.h：.ui 文件编译后生成的 C++ 类
 *   - QComboBox::currentData()：存储额外数据（如枚举值）
 *   - QTimer：周期性任务（每秒扫描串口变化）
 *
 * ==================== 小白课堂：信号槽的"多对多" ====================
 *   构造函数里 m_backend 的 dataReceived 信号只连到了 appendRxData。
 *   但 MainWindow 还会连接 m_module 的 dataReceived 信号到 Chart 模块。
 *   所以数据到达后会发生两件事：
 *     1. 显示在接收区（appendRxData）
 *     2. 发信号给 MainWindow → Chart 模块尝试解析成数字画图
 *   一个信号可以触发多个接收者，互不干扰 —— 这是 Qt 信号槽的重要特性。
 *
 * 【currentText() 和 currentData() 的区别】
 *   下拉框每一项可以有两份数据：
 *     currentText()：用户看到的文字，例如 "1.5"
 *     currentData()：程序内部用的值，例如 QSerialPort::OneAndHalfStop 枚举
 *   显示给人看用 Text，传给函数用 Data，不要把两者搞混。
 */
#include "serialmodule.h"
#include "commonwidgets.h"
#include "ui_serialconfig.h"
#include "settingsmanager.h"
#include <QSerialPort>
#include <QIcon>
#include <QHBoxLayout>

SerialModule::SerialModule(QWidget *parent) : ModuleBase(parent)
{
    // ★ 创建 Backend（Network 层），连接信号到本模块
    m_backend = new SerialBackend(this);
    setupConfigUi();
    refreshPortList();

    // Backend 信号 → UI 方法（分层通信）
    connect(m_backend, &SerialBackend::statusChanged, this, &SerialModule::updateStatus);
    connect(m_backend, &SerialBackend::dataReceived,  this, &SerialModule::appendRxData);
    connect(m_backend, &SerialBackend::errorOccurred, this, [this](const QString &msg) {
        appendLog(msg, Qt::red);
    });

    // 热插拔扫描：每秒检查是否有新串口插入/拔出
    m_scanTimer = new QTimer(this);
    connect(m_scanTimer, &QTimer::timeout, this, &SerialModule::onScanTimer);
    m_scanTimer->start(1000);  // 1000ms = 1 秒
}

SerialModule::~SerialModule()
{
    if (m_isOpen) close();
}

// ==================== 实现 ModuleBase 纯虚函数 ====================

bool SerialModule::open()
{
    if (m_isOpen) return true;

    // 从 UI 控件读取配置参数
    QString portName = m_portCombo->currentText().section(" - ", 0, 0);
    if (portName.isEmpty()) portName = m_portCombo->currentText();
    int baudRate = m_baudCombo->currentText().toInt();
    auto dataBits = static_cast<QSerialPort::DataBits>(m_dataBitsCombo->currentText().toInt());
    auto stopBits = static_cast<QSerialPort::StopBits>(m_stopBitsCombo->currentData().toInt());
    auto parity   = static_cast<QSerialPort::Parity>(m_parityCombo->currentData().toInt());
    auto flow     = static_cast<QSerialPort::FlowControl>(m_flowCombo->currentData().toInt());

    // ★ 所有参数传入 Backend（依赖注入）
    if (!m_backend->open(portName, baudRate, dataBits, stopBits, parity, flow)) {
        appendLog(tr("Serial open failed: %1").arg(m_backend->errorString()), Qt::red);
        return false;
    }

    m_isOpen = true;
    setUiEnabled(false);      // 锁定配置区
    updateStatus(true);       // 更新按钮和 LED

    // 保存最后使用的配置（TODO[练习1]: SettingsManager）
    auto *s = SettingsManager::instance();
    s->setLastSerialPort(portName);
    s->setLastBaudRate(baudRate);

    appendLog(tr("Serial %1 opened (%2bps)").arg(portName).arg(baudRate), QColor("#00AA55"));
    emit statusChanged(true);
    return true;
}

void SerialModule::close()
{
    if (!m_isOpen) return;
    m_backend->close();
    m_isOpen = false;
    setUiEnabled(true);
    appendLog(tr("Serial disconnected"), QColor("#FF8C00"));
    emit statusChanged(false);
}

qint64 SerialModule::writeData(const QByteArray &data)
{
    return m_backend->write(data);
}

// ==================== UI 初始化 ====================

void SerialModule::setupConfigUi()
{
    // ★ .ui 文件的使用方式
    // CMake 的 AUTOUIC 会将 serialconfig.ui 编译为 ui_serialconfig.h
    // Ui::SerialConfig 是一个自动生成的类，包含所有控件的指针
    auto *panel = new QWidget();
    Ui::serialConfigPanel ui;
    ui.setupUi(panel);

    // 获取控件指针（保存为成员变量，后续使用）
    m_portCombo     = ui.portCombo;
    m_baudCombo     = ui.baudCombo;
    m_dataBitsCombo = ui.dataBitsCombo;
    m_stopBitsCombo = ui.stopBitsCombo;
    m_parityCombo   = ui.parityCombo;
    m_flowCombo     = ui.flowCombo;
    m_refreshBtn    = ui.refreshBtn;
    m_openBtn       = ui.openBtn;
    m_led           = ui.statusLed;
    m_saveBtn       = ui.saveBtn;
    m_loadBtn       = ui.loadBtn;
    m_portLabel     = ui.portLabel;
    m_baudLabel     = ui.baudLabel;
    m_dataLabel     = ui.dataBitsLabel;
    m_stopLabel     = ui.stopBitsLabel;
    m_parityLabel   = ui.parityLabel;
    m_flowLabel     = ui.flowLabel;

    // 把配置面板加到 ModuleBase 提供的配置区
    m_configLayout->addWidget(panel);

    // 设置图标
    m_refreshBtn->setIcon(QIcon(":/icons/btn_refresh.svg"));
    m_openBtn->setIcon(QIcon(":/icons/btn_connect.svg"));

    // 将操作按钮移到 m_actionLayout（不受 setUiEnabled 影响）
    m_openBtn->setParent(this);
    m_saveBtn->setParent(this);
    m_loadBtn->setParent(this);
    m_refreshBtn->setParent(this);
    m_actionLayout->addWidget(m_refreshBtn);
    m_actionLayout->addWidget(m_openBtn);
    m_actionLayout->addWidget(m_saveBtn);
    m_actionLayout->addWidget(m_loadBtn);
    m_actionLayout->addStretch();

    // 恢复上次保存的配置
    auto *s = SettingsManager::instance();
    if (!s->lastSerialPort().isEmpty()) {
        int idx = m_portCombo->findText(s->lastSerialPort(), Qt::MatchStartsWith);
        if (idx >= 0) m_portCombo->setCurrentIndex(idx);
    }
    if (s->lastBaudRate() > 0)
        m_baudCombo->setCurrentText(QString::number(s->lastBaudRate()));

    // 填充枚举 ComboBox
    // currentData() 存 QSerialPort 枚举值，currentText() 存显示文字
    m_stopBitsCombo->addItem("1",   QSerialPort::OneStop);
    m_stopBitsCombo->addItem("1.5", QSerialPort::OneAndHalfStop);
    m_stopBitsCombo->addItem("2",   QSerialPort::TwoStop);
    m_parityCombo->addItem(tr("None"),  QSerialPort::NoParity);
    m_parityCombo->addItem(tr("Odd"),   QSerialPort::OddParity);
    m_parityCombo->addItem(tr("Even"),  QSerialPort::EvenParity);
    m_flowCombo->addItem(tr("None"),       QSerialPort::NoFlowControl);
    m_flowCombo->addItem("RTS/CTS",  QSerialPort::HardwareControl);
    m_flowCombo->addItem("XON/XOFF", QSerialPort::SoftwareControl);

    // 连接按钮信号
    connect(m_refreshBtn, &QPushButton::clicked, this, &SerialModule::onRefreshClicked);
    connect(m_openBtn,    &QPushButton::clicked, this, &SerialModule::onOpenCloseClicked);
    connect(m_saveBtn,    &QPushButton::clicked, this, &SerialModule::onSaveConfigClicked);
    connect(m_loadBtn,    &QPushButton::clicked, this, &SerialModule::onLoadConfigClicked);
}

// ==================== UI 回调 ====================

void SerialModule::onOpenCloseClicked() { if (m_isOpen) close(); else open(); }

void SerialModule::onRefreshClicked()
{
    refreshPortList();
    appendLog(tr("Serial port list refreshed"), Qt::darkGray);
}

void SerialModule::onSaveConfigClicked()
{
    QString portName = m_portCombo->currentText().section(" - ", 0, 0);
    if (portName.isEmpty()) portName = m_portCombo->currentText();
    int baudRate = m_baudCombo->currentText().toInt();
    auto *s = SettingsManager::instance();
    s->setLastSerialPort(portName);
    s->setLastBaudRate(baudRate);
    appendLog(tr("Configuration saved: %1 @ %2bps").arg(portName).arg(baudRate), QColor("#00AA55"));
}

void SerialModule::onLoadConfigClicked()
{
    auto *s = SettingsManager::instance();
    QString port = s->lastSerialPort();
    int baud = s->lastBaudRate();
    if (!port.isEmpty()) {
        int idx = m_portCombo->findText(port, Qt::MatchStartsWith);
        if (idx >= 0) m_portCombo->setCurrentIndex(idx);
    }
    if (baud > 0) m_baudCombo->setCurrentText(QString::number(baud));
    appendLog(tr("Configuration loaded: %1 @ %2bps").arg(port).arg(baud), QColor("#0078D4"));
}

// ==================== 串口扫描 ====================

void SerialModule::refreshPortList()
{
    QString current = m_portCombo->currentText();
    m_portCombo->clear();
    const QStringList ports = SerialBackend::availablePorts();
    for (const QString &name : ports) m_portCombo->addItem(name);
    int idx = m_portCombo->findText(current);
    if (idx >= 0) m_portCombo->setCurrentIndex(idx);
}

// 热插拔检测：每秒比较串口列表，有变化时自动刷新
void SerialModule::onScanTimer()
{
    if (m_isOpen) return;  // 已连接时不扫描（串口被占用）
    QStringList current;
    for (int i = 0; i < m_portCombo->count(); ++i)
        current << m_portCombo->itemText(i);
    if (current != SerialBackend::availablePorts())
        refreshPortList();
}

// ==================== 状态更新 ====================

void SerialModule::updateStatus(bool connected)
{
    if (connected) {
        m_openBtn->setText(tr("Close"));
        m_openBtn->setStyleSheet("QPushButton { font-weight: bold; color: red; }");
        m_openBtn->setEnabled(true);
        m_saveBtn->setEnabled(true); m_loadBtn->setEnabled(true);
        m_led->setOn(true);
        m_statusLabel->setText(tr("Connected") + " — " +
            m_portCombo->currentText().section(" - ", 0, 0) + " @ " +
            m_baudCombo->currentText() + "bps");
        m_statusLabel->setStyleSheet("QLabel { color: #00AA55; font-weight: bold; }");
        m_sendBtn->setEnabled(true);
    } else {
        m_openBtn->setText(tr("Open"));
        m_openBtn->setStyleSheet("QPushButton { font-weight: bold; }");
        m_led->setOn(false);
        m_statusLabel->setText(tr("Not connected"));
        m_statusLabel->setStyleSheet("QLabel { color: #888; font-weight: bold; }");
        m_sendBtn->setEnabled(false);
    }
}

void SerialModule::retranslateUi()
{
    ModuleBase::retranslateUi();
    m_portLabel->setText(tr("Serial Port:"));
    m_baudLabel->setText(tr("Baud Rate:"));
    m_dataLabel->setText(tr("Data Bits:"));
    m_stopLabel->setText(tr("Stop Bits:"));
    m_parityLabel->setText(tr("Parity:"));
    m_flowLabel->setText(tr("Flow Control:"));
    m_refreshBtn->setText(tr("Refresh"));
    m_saveBtn->setText(tr("Save Config"));
    m_loadBtn->setText(tr("Load Config"));
    m_parityCombo->clear();
    m_parityCombo->addItem(tr("None"),  QSerialPort::NoParity);
    m_parityCombo->addItem(tr("Odd"),   QSerialPort::OddParity);
    m_parityCombo->addItem(tr("Even"),  QSerialPort::EvenParity);
    m_flowCombo->clear();
    m_flowCombo->addItem(tr("None"),       QSerialPort::NoFlowControl);
    m_flowCombo->addItem("RTS/CTS",  QSerialPort::HardwareControl);
    m_flowCombo->addItem("XON/XOFF", QSerialPort::SoftwareControl);
    updateStatus(m_isOpen);
}
