/**
 * @file    modulebase.cpp
 * @brief   模块抽象基类实现 — 公共 UI 框架 + 数据收发逻辑
 *
 * ==================== 新员工代码阅读指南 ====================
 *
 * 【按这个顺序阅读代码】
 *   1. initUi()         — UI 是怎么搭建的（布局/控件/信号连接）
 *   2. appendRxData()   — 收到数据后怎么显示（Hex/文本切换）
 *   3. onSendClicked()  — 用户点"发送"后发生了什么
 *   4. fromHexString()  — Hex 字符串怎么转 QByteArray
 *   5. toHexString()    — QByteArray 怎么转 Hex 字符串
 *
 * 【关键 Qt 知识点】
 *   - QVBoxLayout / QHBoxLayout：垂直/水平布局
 *   - QTextEdit::insertPlainText：追加文本（对比 setPlainText 会覆盖）
 *   - QScrollBar::setValue：自动滚屏到底部
 *   - QCheckBox::toggled：复选框状态变化信号
 *   - QRegularExpression：正则表达式（Hex 解析用到）
 *   - QTextCursor：文本光标操作
 */
#include "modulebase.h"
#include <QScrollBar>
#include <QRegularExpression>
#include <QDateTime>
#include <QTextCursor>
#include <QIcon>

// ============================================================================
// 构造函数 — 初始化所有公共 UI 和信号槽连接
// ============================================================================
ModuleBase::ModuleBase(QWidget *parent)
    : QWidget(parent)
    , m_isOpen(false)
{
    initUi();           // 1. 搭建 UI 框架（布局/控件/信号连接）
    setUiEnabled(true); // 2. 初始状态：配置可编辑，发送按钮禁用
    m_sendBtn->setEnabled(false);
}

ModuleBase::~ModuleBase() = default;

// ============================================================================
// initUi() — 构建所有模块共享的 UI 框架
//
// 布局结构（从上到下）：
//   ┌──────────────────────────┐
//   │ [配置区] m_configGroupBox │ ← 子类往 m_configLayout 加自己控件
//   ├──────────────────────────┤
//   │ 操作按钮栏 m_actionLayout │ ← 打开/关闭/保存等按钮
//   ├──────────────────────────┤
//   │ [接收区] m_rxEdit (只读)  │ ← 显示收到数据
//   │ □ Hex 显示               │
//   ├──────────────────────────┤
//   │ [发送区] m_txEdit (可写)  │ ← 用户输入待发送数据
//   │ □ Hex 发送               │
//   ├──────────────────────────┤
//   │ [发送] [清接收] [清发送]  │ ← 按钮栏
//   ├──────────────────────────┤
//   │ ● 状态指示               │
//   └──────────────────────────┘
// ============================================================================
void ModuleBase::initUi()
{
    // --- 主布局（垂直）---
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    // ===== 1. 配置区 =====
    // 子类通过 m_configLayout 往这个 GroupBox 里添加自己的配置控件
    m_configGroupBox = new QGroupBox(tr("Configuration"));
    m_configLayout = new QVBoxLayout(m_configGroupBox);
    m_configLayout->setSpacing(2);
    mainLayout->addWidget(m_configGroupBox);

    // ===== 1.5. 操作按钮栏（不受 setUiEnabled 影响）=====
    // 这个布局在配置区外面，setUiEnabled 不会禁用它
    m_actionLayout = new QHBoxLayout();
    m_actionLayout->setSpacing(4);
    mainLayout->addLayout(m_actionLayout);

    // ===== 2. 接收区 =====
    m_rxGroupBox = new QGroupBox(tr("Receive Area"));
    QVBoxLayout *rxLayout = new QVBoxLayout(m_rxGroupBox);

    m_rxEdit = new QTextEdit();
    m_rxEdit->setReadOnly(true);  // 只读，用户不能编辑接收区
    m_rxEdit->document()->setMaximumBlockCount(5000);  // 最多保留 5000 行
    m_rxEdit->setPlaceholderText(tr("Received data will be displayed here..."));
    QFont monoFont("Consolas", 10);  // 等宽字体，方便对齐看 Hex
    m_rxEdit->setFont(monoFont);

    m_hexDisplayChk = new QCheckBox(tr("Hex Display"));
    rxLayout->addWidget(m_rxEdit);
    rxLayout->addWidget(m_hexDisplayChk);
    mainLayout->addWidget(m_rxGroupBox, 1);  // stretch=1：占据剩余空间

    // ===== 3. 发送区 =====
    m_txGroupBox = new QGroupBox(tr("Send Area"));
    QVBoxLayout *txLayout = new QVBoxLayout(m_txGroupBox);

    m_txEdit = new QTextEdit();
    m_txEdit->document()->setMaximumBlockCount(1000);
    m_txEdit->setPlaceholderText(tr("Enter data to send..."));
    m_txEdit->setFont(monoFont);

    m_hexSendChk = new QCheckBox(tr("Hex Send"));
    txLayout->addWidget(m_txEdit);
    txLayout->addWidget(m_hexSendChk);
    mainLayout->addWidget(m_txGroupBox, 1);

    // ===== 4. 按钮栏 =====
    QHBoxLayout *btnLayout = new QHBoxLayout();

    m_sendBtn      = new QPushButton(tr("Send"));
    m_sendBtn->setIcon(QIcon(":/icons/btn_send.svg"));
    m_clearRxBtn   = new QPushButton(tr("Clear Rx"));
    m_clearRxBtn->setIcon(QIcon(":/icons/btn_clear.svg"));
    m_clearTxBtn   = new QPushButton(tr("Clear Tx"));
    m_clearTxBtn->setIcon(QIcon(":/icons/btn_clear.svg"));

    m_sendBtn->setMinimumHeight(32);
    m_clearRxBtn->setMinimumHeight(28);
    m_clearTxBtn->setMinimumHeight(28);

    // 发送按钮加蓝色背景突出
    m_sendBtn->setStyleSheet(
        "QPushButton { background-color: #0078D4; color: white; "
        "font-weight: bold; border-radius: 4px; }"
        "QPushButton:hover { background-color: #106EBE; }"
        "QPushButton:pressed { background-color: #005A9E; }"
        "QPushButton:disabled { background-color: #CCC; }");

    btnLayout->addWidget(m_sendBtn);
    btnLayout->addWidget(m_clearRxBtn);
    btnLayout->addWidget(m_clearTxBtn);
    btnLayout->addStretch();  // 弹簧，把按钮挤到左边
    mainLayout->addLayout(btnLayout);

    // ===== 5. 状态栏 =====
    QHBoxLayout *statusLayout = new QHBoxLayout();
    m_statusLabel = new QLabel(tr("● Not connected"));
    m_statusLabel->setStyleSheet(
        "QLabel { color: #888; font-weight: bold; padding: 2px; }");
    statusLayout->addWidget(m_statusLabel);
    statusLayout->addStretch();
    mainLayout->addLayout(statusLayout);

    // ===== 信号槽连接 =====
    // ★ 这是 Qt 的核心机制：对象间通过信号槽通信，发送者和接收者完全解耦
    connect(m_sendBtn,        &QPushButton::clicked, this, &ModuleBase::onSendClicked);
    connect(m_clearRxBtn,     &QPushButton::clicked, this, &ModuleBase::onClearRxClicked);
    connect(m_clearTxBtn,     &QPushButton::clicked, this, &ModuleBase::onClearTxClicked);
    connect(m_hexDisplayChk, &QCheckBox::toggled,   this, &ModuleBase::onHexDisplayToggled);
    connect(m_hexSendChk,    &QCheckBox::toggled,   this, &ModuleBase::onHexSendToggled);
}

// ============================================================================
// setUiEnabled() — 锁定/解锁配置区
//
// 连接成功后 → 配置区禁用（锁定串口号/端口号/波特率等，防止误操作）
// 断开后 → 配置区恢复可编辑
// ============================================================================
void ModuleBase::setUiEnabled(bool enabled)
{
    m_configGroupBox->setEnabled(enabled);  // 配置区整体启用/禁用
    m_sendBtn->setEnabled(!enabled);        // 只有连接后才能发送
}

// ============================================================================
// onSendClicked() — 用户点击"发送"按钮
//
// 数据流：
//   1. 从 m_txEdit 获取用户输入文本
//   2. 如果是 Hex 模式 → fromHexString() 转为 QByteArray
//   3. 否则 → 直接取 UTF-8 字节
//   4. 调用子类实现的 writeData() 写入设备
//   5. 发送成功 → emit dataSent() 信号
// ============================================================================
void ModuleBase::onSendClicked()
{
    if (!m_isOpen) return;

    QString text = m_txEdit->toPlainText();
    if (text.isEmpty()) return;

    // Hex 模式 vs 文本模式
    QByteArray data;
    if (m_hexSendChk->isChecked()) {
        data = fromHexString(text);  // "48 65 6C" → {0x48,0x65,0x6C}
        if (data.isEmpty()) {
            appendLog("Error: Invalid Hex string", Qt::red);
            return;
        }
    } else {
        data = text.toUtf8();  // 文本 → UTF-8 字节
    }

    // ★ 多态：writeData() 是纯虚函数，具体实现在子类
    qint64 written = writeData(data);
    if (written < 0) {
        appendLog("Send failed", Qt::red);
    } else {
        emit dataSent(data);
        // 发送的数据也在接收区回显（蓝色标记，与接收区分）
        QString sentInfo = QString("[Tx ← %1 bytes] ").arg(written);
        if (m_hexDisplayChk->isChecked())
            appendLog(sentInfo + toHexString(data), QColor("#0078D4"));
        else
            appendLog(sentInfo + QString::fromUtf8(data), QColor("#0078D4"));
    }
}

void ModuleBase::onClearRxClicked() { m_rxEdit->clear(); }
void ModuleBase::onClearTxClicked() { m_txEdit->clear(); }
void ModuleBase::onHexDisplayToggled(bool) {}   // 状态由 m_hexDisplayChk 实时读取
void ModuleBase::onHexSendToggled(bool) {}

// ============================================================================
// appendRxData() — 收到数据后显示在接收区
//
// 自动处理：
//   - Hex 显示：勾选 m_hexDisplayChk → 转为 "48 65 6C 6C 6F" 格式
//   - 追加换行：每条数据末尾加 \n，避免多帧数据粘连
//   - 自动滚屏：滚动到底部（用户不用手动拖滚动条）
//   - emit dataReceived(data)：通知外部监听者（如 Chart 模块）有新数据
// ============================================================================
void ModuleBase::appendRxData(const QByteArray &data)
{
    QString text;
    if (m_hexDisplayChk->isChecked())
        text = toHexString(data);       // QByteArray → Hex 字符串
    else
        text = QString::fromUtf8(data); // QByteArray → UTF-8 文本

    m_rxEdit->moveCursor(QTextCursor::End);
    m_rxEdit->insertPlainText(text);
    if (!text.endsWith('\n'))
        m_rxEdit->insertPlainText("\n");

    // 自动滚屏到底部
    QScrollBar *sb = m_rxEdit->verticalScrollBar();
    sb->setValue(sb->maximum());

    emit dataReceived(data);  // 通知外部：有新数据到达
}

// ============================================================================
// appendLog() — 追加系统日志（非数据内容）
//
// 用于显示"连接成功""断开连接""发送失败"等系统提示。
// 带时间戳 + 颜色，用 HTML 格式插入。
// 日志和数据分开显示，方便阅读。
// ============================================================================
void ModuleBase::appendLog(const QString &text, const QColor &color)
{
    QString timestamp = QDateTime::currentDateTime().toString("[hh:mm:ss] ");
    m_rxEdit->moveCursor(QTextCursor::End);

    // 用 HTML <span> 设置颜色
    QString html = QString("<span style='color:%1;'>%2%3</span><br>")
                       .arg(color.name(), timestamp, text.toHtmlEscaped());
    m_rxEdit->insertHtml(html);

    QScrollBar *sb = m_rxEdit->verticalScrollBar();
    sb->setValue(sb->maximum());
}

// ============================================================================
// toHexString() — QByteArray → Hex 字符串
//
// 例：{0x48, 0x65, 0x6C} → "48 65 6C"
// separator 默认 " "（空格），可以自定义（如 ":" → "48:65:6C"）
// ============================================================================
QString ModuleBase::toHexString(const QByteArray &data, const QString &separator)
{
    if (separator == " ") {
        // Qt 内置的高效路径
        return QString(data.toHex(' ')).toUpper();
    }
    // 自定义分隔符：手动拼接
    QString result;
    for (int i = 0; i < data.size(); ++i) {
        if (i > 0) result += separator;
        result += QString("%1").arg(
            static_cast<unsigned char>(data.at(i)), 2, 16, QChar('0')).toUpper();
    }
    return result;
}

// ============================================================================
// fromHexString() — Hex 字符串 → QByteArray
//
// 例："48 65 6C" 或 "48656C" 或 "0x48 0x65" → {0x48, 0x65, 0x6C}
//
// 容错处理（对用户友好）：
//   1. 去掉所有空白字符（空格/换行/制表符）
//   2. 去掉 "0x"/"0X" 前缀
//   3. 去掉结尾 "h"/"H" 后缀
//   4. 检查是否纯 Hex 字符（0-9 A-F a-f）
//   5. 奇数长度补前导 0
// ============================================================================
QByteArray ModuleBase::fromHexString(const QString &hexStr)
{
    QString cleaned = hexStr;
    cleaned.remove(QRegularExpression("[\\s,;]+"));      // 去空白/逗号/分号
    cleaned.remove("0x", Qt::CaseInsensitive);            // 去 "0x" 前缀
    cleaned.remove(QRegularExpression("[hH]$"));          // 去结尾 "h"/"H"

    if (!cleaned.isEmpty() && !cleaned.contains(QRegularExpression("[^0-9A-Fa-f]"))) {
        if (cleaned.size() % 2 != 0)                      // 奇数长度补 0
            cleaned.prepend('0');
        return QByteArray::fromHex(cleaned.toUtf8());
    }
    return QByteArray();
}

// ============================================================================
// retranslateUi — 语言切换时重新设置所有 UI 文本
// ============================================================================
void ModuleBase::retranslateUi()
{
    m_configGroupBox->setTitle(tr("Configuration"));
    m_rxGroupBox->setTitle(tr("Receive Area"));
    m_txGroupBox->setTitle(tr("Send Area"));
    m_rxEdit->setPlaceholderText(tr("Received data will be displayed here..."));
    m_txEdit->setPlaceholderText(tr("Enter data to send..."));
    m_hexDisplayChk->setText(tr("Hex Display"));
    m_hexSendChk->setText(tr("Hex Send"));
    m_sendBtn->setText(tr("Send"));
    m_clearRxBtn->setText(tr("Clear Rx"));
    m_clearTxBtn->setText(tr("Clear Tx"));
}
