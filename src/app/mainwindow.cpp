/**
 * @file    mainwindow.cpp
 * @brief   主窗口实现 — 模块组装
 *
 * ==================== 新员工培训要点 ====================
 *
 * 【代码结构】
 *   构造函数 → 创建模块、组织标签页
 *   setupMenuBar() → 菜单栏（主题切换等）
 *   closeEvent() → 窗口关闭清理
 *   changeEvent() → 多语言切换（练习2）
 *
 * 【练习题标记】
 *   TODO[练习1] — 需要实现 SettingsManager 持久化
 *   TODO[练习2] — 需要实现 LanguageManager 多语言
 */
#include "mainwindow.h"
#include "serialmodule.h"
#include "udpmodule.h"
#include "thememanager.h"
#include "tcpmodule.h"
#include "httpmodule.h"
#include "mqttmodule.h"   // 【新增】MQTT 标签页模块
#include "chartmodule.h"  // 【图表模块】实时曲线页

// TODO[练习1]: #include "settingsmanager.h"
#include "languagemanager.h"   // 【练习2】语言切换菜单需要访问单例

#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QStatusBar>
#include <QCloseEvent>
#include <QMessageBox>
#include <QKeySequence>
#include <QIcon>
#include <QFile>
#include <QApplication>
#include <QThread>
#include <QMutex>
#include <QElapsedTimer>
#include <QVariantMap>   // 【图表模块】MQTT → Chart 的结构化数据
#include <cstring>
#include <cmath>
#include <vector>
#include <memory>
#include <QQmlContext>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    retranslateUi();
    resize(900, 650);
    setMinimumSize(600, 450);

    m_tabWidget = new QTabWidget(this);
    m_tabWidget->setTabPosition(QTabWidget::North);
    m_tabWidget->setDocumentMode(true);

    m_serialModule = new SerialModule();
    m_tabWidget->addTab(m_serialModule, QIcon(":/icons/tab_serial.svg"), tr("Serial"));

    // 2. 创建 UDP 模块 → 标签页 1
    m_udpModule = new UdpModule();
    m_tabWidget->addTab(m_udpModule, QIcon(":/icons/tab_udp.svg"), tr("UDP"));

    // ==========================================
    // 3. 创建 TCP 模块 (QML 界面) → 标签页 2
    // ==========================================
    m_tcpModule = new TcpModule(this); // 这里假设你之前写好了 TcpModule 类
    m_tabWidget->addTab(m_tcpModule, QIcon(":/icons/tab_tcp.svg"), tr("TCP"));

    m_httpModule = new HttpModule();
    m_tabWidget->addTab(m_httpModule, QIcon(":/icons/tab_http.svg"), tr("HTTP"));

    // ==========================================
    // 5. 创建 MQTT 模块 → 标签页 4（从 MQTT 工程并入）
    //    模块内部自带 QML 界面：连接 Broker、订阅、发布、配置保存/加载
    // ==========================================
    m_mqttModule = new MqttModule(this);
    m_tabWidget->addTab(m_mqttModule, QIcon(":/icons/tab_mqtt.svg"), tr("MQTT"));

    // ==========================================
    // 6. 【图表模块】Chart 页 → 标签页 5
    //    图表本身不发数据，只监听其他模块的 dataReceived 信号来画曲线
    // ==========================================
    m_chartModule = new ChartModule(this);
    // 复用资源里已有的刷新图标（和 demo002 一致），无需改 qrc
    m_tabWidget->addTab(m_chartModule,
        QIcon(":/icons/btn_refresh.svg"), tr("Chart"));

    // ------------------------------------------
    // 【小白课堂：数据是怎么"流"到图表的？】
    //   想象五个模块是五个"供水站"，图表是"水池"：
    //   每个供水站收到水（数据）时，都会打开阀门（发 dataReceived 信号），
    //   水顺着管道（connect）流进 feedData()，最后汇入水池（Chart）。
    //
    //   connect(供水站, 信号, 接收方, 处理方式) 就是铺管道的动作：
    //   下面五行把 Serial/TCP/UDP/HTTP/MQTT 五个模块的 dataReceived
    //   全接到了同一个 feedChart 上，所以哪个页签收到数据，图表都能画。
    //
    //   ⚠️ 为什么有时看不到曲线？三个常见原因：
    //      1) 图表只画"收到的数据"(RX)，不画"发出去的"(TX)——发出去不算；
    //      2) 内容必须能解析成数字，发 "hello" 这种文本会被丢弃；
    //      3) 一个点连不成线，至少连续发 3~5 个数字才看得出折线。
    // ------------------------------------------
    // 这个 lambda 就是"管道尽头的水龙头"：数据到这里就被倒进图表
    auto feedChart = [this](const QByteArray &data) {
        if (m_chartModule) m_chartModule->feedData(data);
    };
    connect(m_serialModule, &SerialModule::dataReceived, this, feedChart);
    connect(m_tcpModule,    &TcpModule::dataReceived,    this, feedChart);
    connect(m_udpModule,    &UdpModule::dataReceived,    this, feedChart);
    connect(m_httpModule,   &HttpModule::dataReceived,   this, feedChart);
    connect(m_mqttModule,   &MqttModule::dataReceived,   this, feedChart);

    // 【资料 3.7.2】MQTT 额外发一份带 Topic 的结构化数据，
    // Chart 据此按 Topic 分系列（最多 24 条不同颜色的曲线）
    connect(m_mqttModule, &MqttModule::forwardToChart, this,
            [this](const QVariantMap &data) {
                if (m_chartModule) m_chartModule->feedData(data);
            });

    setCentralWidget(m_tabWidget);
    setupMenuBar();
    setupStatusBar();

    // TODO[练习1] — 恢复窗口状态
    // 提示：SettingsManager::instance()->windowGeometry()
    // 参考：https://doc.qt.io/qt-6/qwidget.html#saveGeometry

    // TODO[练习2] — 加载上次选择的语言
    // 提示：LanguageManager::instance()->setLanguage(...)
    // 参考：https://doc.qt.io/qt-6/qtranslator.html
}

MainWindow::~MainWindow() = default;

// ============================================================================
// 语言切换
// ============================================================================
// TODO[练习2] — 实现完整的语言切换
// 当前只处理了标签页文字更新，还需要：
//   1. 加载对应 .qm 翻译文件
//   2. 通知各模块 retranslateUi()
//   3. 持久化语言选择
void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
        setupMenuBar();
        setupStatusBar();
        m_serialModule->retranslateUi();
        m_udpModule->retranslateUi();
        m_tcpModule->retranslateUi();   // 【补齐】TCP：基类收发区 + QML 面板
        m_httpModule->retranslateUi();
        m_mqttModule->retranslateUi();  // 【新增】MQTT 模块的界面文字也要跟着刷新
        m_tabWidget->setTabText(0, tr("Serial"));
        m_tabWidget->setTabText(1, tr("UDP"));
        m_tabWidget->setTabText(2, tr("TCP"));      //tcp
        m_tabWidget->setTabText(3, tr("HTTP"));     // 【补齐】标签页 3 = HTTP
        m_tabWidget->setTabText(4, tr("MQTT"));     // 【新增】标签页 4 = MQTT
        m_tabWidget->setTabText(5, tr("Chart"));    // 【图表模块】标签页 5 = Chart
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::retranslateUi()
{
    setWindowTitle(tr("Serial Debug Assistant - Demo"));
}

// ============================================================================
// 菜单栏
// ============================================================================
void MainWindow::setupMenuBar()
{
    menuBar()->clear();
    QMenu *settingsMenu = menuBar()->addMenu(tr("&Settings"));

    QAction *clearAllAction = settingsMenu->addAction(tr("Clear All Rx"));
    connect(clearAllAction, &QAction::triggered, this, [this]() {
        m_serialModule->clearRx(); m_udpModule->clearRx();
        // 【新增】MQTT 模块同样实现 clearRx() 接口，保持菜单语义一致。
        // QML 面板自带消息记录，重新连接时会自动清空。
        if (m_mqttModule) m_mqttModule->clearRx();
    });

    settingsMenu->addSeparator();

    // ---------- 主题切换 ----------
    QMenu *themeMenu = settingsMenu->addMenu(tr("Theme"));
    QActionGroup *themeGroup = new QActionGroup(this);
    themeGroup->setExclusive(true);

    QAction *dayAction = themeMenu->addAction(tr("&Day"));
    dayAction->setCheckable(true);
    dayAction->setChecked(ThemeManager::instance()->currentTheme() == ThemeManager::Day);
    themeGroup->addAction(dayAction);

    QAction *nightAction = themeMenu->addAction(tr("&Night"));
    nightAction->setCheckable(true);
    nightAction->setChecked(ThemeManager::instance()->currentTheme() == ThemeManager::Night);
    themeGroup->addAction(nightAction);

    connect(dayAction, &QAction::triggered, this, [this]() { applyTheme(ThemeManager::Day); });
    connect(nightAction, &QAction::triggered, this, [this]() { applyTheme(ThemeManager::Night); });

    // ---------- 语言切换 ----------
    QMenu *langMenu = settingsMenu->addMenu(tr("Language"));
    QActionGroup *langGroup = new QActionGroup(this);
    langGroup->setExclusive(true);

    auto addLangAction = [this, langMenu, langGroup](const QString &text, LanguageManager::Language lang) {
        QAction *a = langMenu->addAction(text);
        a->setCheckable(true);
        a->setChecked(LanguageManager::instance()->currentLanguage() == lang);
        langGroup->addAction(a);
        connect(a, &QAction::triggered, this, [lang]() {
            LanguageManager::instance()->setLanguage(lang);
        });
    };
    addLangAction(tr("Chinese"),  LanguageManager::Chinese);
    addLangAction(tr("English"),  LanguageManager::English);
    addLangAction(tr("Japanese"), LanguageManager::Japanese);

    settingsMenu->addSeparator();

    QAction *exitAction = settingsMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QMainWindow::close);

    // ---------- 帮助菜单 ----------
    QMenu *helpMenu = menuBar()->addMenu(tr("&Help"));
    QAction *aboutAction = helpMenu->addAction(tr("&About"));
    connect(aboutAction, &QAction::triggered, this, [this]() {
        QMessageBox::about(this, tr("About"),
            QString("<h3>%1 v1.0</h3><p>%2</p><hr><p>%3</p><p>%4</p>")
                .arg(tr("Serial Debug Assistant - Demo"),
                     tr("A modular serial/UDP debug tool based on Qt6/C++"),
                     tr("Architecture: App -> UI -> Network -> Core"),
                     tr("New Employee Training Edition")));
    });

    // ================================================================
    // [GDB 调试培训] Debug 子菜单 — 5 种经典崩溃场景
    // 每种场景覆盖不同的 GDB 功能组合
    // ================================================================
    QMenu *debugMenu = helpMenu->addMenu(tr("[GDB Debug] Crash Scenarios"));

    auto addDebugAction = [&](const QString &title, void (MainWindow::*slot)()) {
        QAction *act = debugMenu->addAction(title);
        connect(act, &QAction::triggered, this, slot);
    };

    addDebugAction(tr("1. Null Pointer Dereference"),       &MainWindow::debugNullPointer);
    addDebugAction(tr("2. Stack Buffer Overflow"),          &MainWindow::debugStackOverflow);
    addDebugAction(tr("3. Use-After-Free"),                 &MainWindow::debugUseAfterFree);
    addDebugAction(tr("4. Multi-Layer Corrupted Data"),     &MainWindow::debugCorruptedData);
    addDebugAction(tr("5. Division by Zero"),               &MainWindow::debugDivByZero);
}

void MainWindow::applyTheme(ThemeManager::Theme theme)
{
    auto *mgr = ThemeManager::instance();
    mgr->setTheme(theme);
    QFile qssFile(mgr->qssPath());
    if (qssFile.open(QFile::ReadOnly)) {
        qApp->setStyleSheet(QString::fromUtf8(qssFile.readAll()));
        qssFile.close();
    }
    m_tabWidget->setTabIcon(0, QIcon(mgr->iconPath("tab_serial.svg")));
    m_tabWidget->setTabIcon(1, QIcon(mgr->iconPath("tab_udp.svg")));
    m_tabWidget->setTabIcon(2, QIcon(mgr->iconPath("tab_tcp.svg")));   // 【新增】TCP 标签图标跟随主题
    m_tabWidget->setTabIcon(3, QIcon(mgr->iconPath("tab_http.svg")));  // 【新增】HTTP 标签图标跟随主题
    m_tabWidget->setTabIcon(4, QIcon(mgr->iconPath("tab_mqtt.svg")));  // 【新增】MQTT 标签图标跟随主题
}

void MainWindow::setupStatusBar()
{
    statusBar()->showMessage(tr("Ready"));
}

// ============================================================================
// 窗口关闭
// ============================================================================
void MainWindow::closeEvent(QCloseEvent *event)
{
    // TODO[练习1] — 保存窗口状态
    // 提示：SettingsManager::instance()->setWindowGeometry(saveGeometry());
    //       SettingsManager::instance()->setWindowState(saveState());

    // 关闭各模块连接
    if (m_serialModule) m_serialModule->close();
    if (m_udpModule)    m_udpModule->close();
    if (m_tcpModule)    m_tcpModule->close();
    if (m_mqttModule)   m_mqttModule->close();   // 【新增】关闭 MQTT 连接，礼貌发送 DISCONNECT

    event->accept();
}

// ============================================================================
// [GDB 调试培训] 5 种经典 Bug 场景，覆盖 GDB 主要功能
// ============================================================================
//
// ┌─────────────────────────────────────────────────────────────────────┐
// │                    GDB 功能覆盖率矩阵                                │
// ├──────────────┬──────────────────────────────────────────────────────┤
// │ GDB 命令      │ 场景1   场景2   场景3   场景4   场景5                │
// │              │ 空指针  栈溢出  UAF     数据损坏 除零                 │
// ├──────────────┼──────────────────────────────────────────────────────┤
// │ bt / bt full │  ✓       ✓       ✓       ✓★      ✓                   │
// │ frame N      │  ✓       ✓       ✓       ✓★      ✓                   │
// │ up / down    │          ✓               ✓★                          │
// │ info locals  │  ✓       ✓       ✓       ✓★      ✓                   │
// │ info args    │  ✓       ✓       ✓       ✓★      ✓                   │
// │ print/p      │  ✓       ✓       ✓       ✓★      ✓                   │
// │ x/ (memory)  │          ✓★      ✓★      ✓★                          │
// │ info reg     │          ✓★                      ✓★                  │
// │ disas        │          ✓★                              ✓★          │
// │ watch        │                  ✓★      ✓                           │
// │ display      │                  ✓★                                  │
// │ cond. bp     │                          ✓★                          │
// │ break        │  ✓       ✓       ✓       ✓       ✓                   │
// │ step/next    │  ✓       ✓       ✓       ✓       ✓                   │
// │ finish       │          ✓       ✓       ✓       ✓                   │
// │ info threads │                  ✓★                                  │
// │ signal       │                                          ✓★          │
// │ handle       │                                          ✓★          │
// └──────────────┴──────────────────────────────────────────────────────┘
// ★ = 该场景的最佳演示命令
//
// 使用方式：
//   1. Qt Creator → F5 启动调试（或 gdb ./app + run）
//   2. Help → [GDB Debug] Crash Scenarios → 选择场景
//   3. 崩溃后按对应场景的【GDB 教学步骤】操作
//   4. 建议按顺序练习：场景1 → 场景2 → 场景3 → 场景4 → 场景5

// ======================================================================
// 场景1: 空指针解引用
// Bug 类型: NULL Pointer Dereference → SIGSEGV
//
// 模拟: 通过多层函数调用传递未初始化的指针，真实地再现大型项目中
//        构造函数遗漏初始化、条件分支未覆盖全路径等问题。
//
// 覆盖 GDB: bt / info locals / print / frame / break / step / next
// ======================================================================

namespace {
// 模拟配置读取器 — 有时候返回有效指针，有时候返回 nullptr
struct ConfigReader {
    int *m_storage = nullptr;
    bool m_initialized = false;

    int* fetchSetting(const char *key) {
        if (!m_initialized || !key || std::strlen(key) == 0)
            return nullptr;                     // ← 配置未加载，返回空
        return m_storage;
    }
};

// 中间层1: 获取系统参数
int* getSystemParameter(ConfigReader &cfg) {
    return cfg.fetchSetting("system.port");     // ← 可能为 nullptr
}

// 中间层2: 转换参数（未做空指针检查 — 这是真实项目中常见的遗漏）
int convertToPort(int *raw) {
    return (*raw) & 0xFFFF;                     // ← 崩溃点: 解引用 nullptr
}

// 中间层3: 业务逻辑入口
int initializePort(ConfigReader &cfg) {
    int *param = getSystemParameter(cfg);
    return convertToPort(param);                 // ← 直接传递，未检查
}
} // namespace

void MainWindow::debugNullPointer()
{
    // 培训提示：请先在这里设置断点 (break mainwindow.cpp:XXX)
    //           然后单步 (step) 进入各函数观察调用链

    ConfigReader cfg;                            // m_initialized = false
    // cfg.m_initialized = true;                 // ← 试试取消注释，Bug 就消失了

    volatile int port = initializePort(cfg);     // ← 4 层调用后崩溃
    Q_UNUSED(port);

    // 【GDB 教学步骤】
    // 1. 崩溃后 → bt full        (观察完整调用栈, 看参数是如何层层传递的)
    // 2. frame 4 → info locals   (检查 ConfigReader::fetchSetting 为何返回 null)
    // 3. frame 3 → print raw     (确认上层拿到了 null)
    // 4. frame 2 → print raw     (convertToPort 收到的就是 null)
    // 5. frame 1 → print param   (initializePort 没有做防御检查)
    // 6. 在 launch.json / gdb 里设置 catch throw 可以看到 C++ 异常
    //
    // 【根因】ConfigReader 未调用 init() → fetchSetting 返回 nullptr
    //         中间层没有做空指针防御 → 崩溃
    // 【修复】在 convertToPort 入口加: if (!raw) return -1;
}

// ======================================================================
// 场景2: 栈缓冲区溢出 + 返回地址覆盖
// Bug 类型: Stack Buffer Overflow → SIGSEGV / Stack Smashing
//
// 模拟: 固定大小缓冲区接收用户输入时未做边界检查（经典 C 风格 Bug），
//        溢出数据覆盖栈上的相邻变量乃至返回地址。
//
// 覆盖 GDB: info registers / disas / x/ 检查栈帧 / frame up/down
// ======================================================================

namespace {

// 故意用 C 风格字符串操作（容易溢出的根源）
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-overflow"
#pragma GCC diagnostic ignored "-Warray-bounds"
#pragma GCC diagnostic ignored "-Wformat-overflow"

struct PacketHeader {
    unsigned char magic[2];      // 魔数 0xA5 0x5A
    unsigned char length;        // 声称的长度
    unsigned char checksum;      // 校验和
};

// 解析函数：存在缓冲区溢出漏洞
// 问题: length 字段为 unsigned char（0-255），但 local_buf 只有 32 字节
//       攻击者构造 length=255 的数据包 → memcpy 拷贝 255 字节到 32 字节缓冲区
bool parsePacketVulnerable(const unsigned char *raw, int rawLen) {
    if (rawLen < 4) return false;

    PacketHeader hdr;
    std::memcpy(&hdr, raw, sizeof(PacketHeader));

    // 没有检查 hdr.length 是否 >= 32 !!
    unsigned char localBuf[32];                  // ← 栈上 32 字节
    unsigned char computedChecksum = 0;

    // 故意: 不检查边界, 直接 memcpy
    // 当 length > 32 时, 溢出数据会覆盖 localBuf 之后的栈内容:
    //   [localBuf 32B][computedChecksum][canary(如果有)][saved ebp/rbp][return address]
    std::memcpy(localBuf, raw + sizeof(PacketHeader), hdr.length);  // ← 栈溢出!

    // 计算简单校验和（这些操作可能在栈被破坏后已无意义）
    for (int i = 0; i < hdr.length; ++i) {
        computedChecksum ^= localBuf[i];
    }

    return computedChecksum == hdr.checksum;
}

#pragma GCC diagnostic pop

} // namespace

void MainWindow::debugStackOverflow()
{
    // 构造恶意数据包: 声称 length=200, 实际 payload 超大
    unsigned char malicious[300];
    std::memset(malicious, 'A', sizeof(malicious));

    // 填入合法包头
    malicious[0] = 0xA5;                         // magic[0]
    malicious[1] = 0x5A;                         // magic[1]
    malicious[2] = 200;                          // length: 声称 200 字节!
    malicious[3] = 0x00;                         // checksum

    // payload: 从 offset 4 开始, 全部是 'A' (0x41)
    // parsePacketVulnerable 会把这 200 字节拷贝到 32 字节缓冲区
    volatile bool ok = parsePacketVulnerable(malicious, sizeof(malicious));
    Q_UNUSED(ok);

    // 【GDB 教学步骤】
    // 1. 崩溃后 → bt            (观察调用栈是否被破坏)
    //           → info frame    (查看当前栈帧信息)
    //           → info registers(观察 RBP/RSP/RIP, RIP 是否被 'A' 覆盖)
    //           → x/40xw $rsp   (检查栈内存原始内容, 找 0x41414141)
    //           → disas /s $pc  (反汇编崩溃位置)
    //
    // 2. 如果没有立即崩溃但程序行为异常:
    //    break parsePacketVulnerable
    //    run → step 到 memcpy → print sizeof(localBuf) (32)
    //    → print hdr.length (200) → 发现 200 > 32 !
    //
    // 【根因】未校验 length 字段, 导致栈缓冲区溢出
    // 【修复】if (hdr.length > sizeof(localBuf)) return false;
}

// ======================================================================
// 场景3: 释放后使用 (Use-After-Free)
// Bug 类型: Use-After-Free → SIGSEGV / Heap Corruption
//
// 模拟: 多线程场景下, 一个线程释放了共享对象, 另一线程仍在访问。
//        这是 C++ 项目中最难调试的 Bug 之一。
//
// 覆盖 GDB: watch / display / x/ 检查堆内存 / info threads
// ======================================================================

namespace {

struct SensorData {
    int    id;
    double temperature;
    double humidity;
    char   label[32];

    SensorData(int i, double t, double h) : id(i), temperature(t), humidity(h) {
        std::snprintf(label, sizeof(label), "Sensor-%03d", i);
    }

    void dump() const {
        // 如果将 label 填充到 32 字节边界, 可以更容易观察内存变化
        volatile double avg = (temperature + humidity) * 0.5;
        Q_UNUSED(avg);
    }
};

// 全局共享指针（模拟真实项目中跨模块共享的对象）
static SensorData     *g_sharedSensor    = nullptr;
static QMutex          g_sensorMutex;
static volatile bool   g_stopSensorThread = false;

// 线程 A: 生产者 — 定期创建/销毁传感器对象
class SensorProducer : public QThread {
public:
    void run() override {
        for (int cycle = 0; cycle < 3 && !g_stopSensorThread; ++cycle) {
            {
                QMutexLocker lock(&g_sensorMutex);

                // 删除旧对象
                if (g_sharedSensor) {
                    delete g_sharedSensor;
                    g_sharedSensor = nullptr;
                }

                // 创建新对象
                g_sharedSensor = new SensorData(cycle,
                    20.0 + cycle * 3.5,
                    55.0 + cycle * 2.1);
            }
            msleep(100);
        }
    }
};

// 线程 B: 消费者 — 持续读取传感器数据（可能在对象被释放后访问）
class SensorConsumer : public QThread {
public:
    void run() override {
        for (int i = 0; i < 10 && !g_stopSensorThread; ++i) {
            QMutexLocker lock(&g_sensorMutex);
            if (g_sharedSensor) {
                g_sharedSensor->dump();           // ← 竞争窗口: 可能在 dump() 执行期间
            }                                     //   SensorProducer 释放了对象
            msleep(30);
        }
    }
};

} // namespace

void MainWindow::debugUseAfterFree()
{
    // 注意: 这是非确定性 Bug, 可能不会每次都崩溃
    // 如果没崩溃, 重新运行几次, 或在 GDB 中设置:
    //   watch g_sharedSensor   (监视指针变化)
    //   display *g_sharedSensor (每次停下时自动显示)

    g_stopSensorThread = false;
    g_sharedSensor = new SensorData(0, 20.0, 55.0);

    SensorProducer producer;
    SensorConsumer consumer;

    producer.start();
    consumer.start();

    producer.wait();
    consumer.wait();

    // 清理
    QMutexLocker lock(&g_sensorMutex);
    delete g_sharedSensor;
    g_sharedSensor = nullptr;
    g_stopSensorThread = false;

    // 【GDB 教学步骤】
    // 1. 首先在前台跑几次程序，如果没崩溃:
    //    break SensorProducer::run (line: delete g_sharedSensor)
    //    break SensorConsumer::run (line: g_sharedSensor->dump())
    //    run → 在断点之间交替观察
    //
    // 2. GDB 高级技巧:
    //    watch g_sharedSensor          (每当指针变化时停下来)
    //    info threads                  (列出所有线程)
    //    thread 2 → bt                 (查看线程 2 的调用栈)
    //    thread apply all bt           (所有线程的调用栈)
    //
    // 3. 崩溃后:
    //    x/32xw g_sharedSensor         (查看指针指向的内存区域)
    //                    如果内存已被填充特殊模式 (如 0xFEEEFEEE),
    //                    说明内存已被释放回堆管理器
    //    print g_sharedSensor->id      (可能读到垃圾值)
    //
    // 【根因】对象在 B 线程使用期间被 A 线程释放, 竞态窗口 30ms
    // 【修复】使用 QSharedPointer<SensorData> 或改进锁的范围
}

// ======================================================================
// 场景4: 多层调用栈 + 数据逐步损坏
// Bug 类型: Logic Bug → 错误累积 → 最终崩溃
//
// 模拟: 一个数据点在多层函数传递中逐步被错误修改,
//        最终表现为数组越界访问。需要逐帧回溯找到原始错误点。
//
// 覆盖 GDB: bt full / frame N / up / down / cond. break / reverse-step
// ======================================================================

namespace {

// 模拟传感器原始数据
struct RawSample {
    int    channel;
    double value;
    int    timestamp_ms;
};

// 模拟环形缓冲区
class RingBuffer {
public:
    static constexpr int CAPACITY = 16;
    RawSample m_samples[CAPACITY];
    int m_writeIdx = 0;
    int m_count    = 0;

    void push(const RawSample &s) {
        m_samples[m_writeIdx] = s;
        m_writeIdx = (m_writeIdx + 1) % CAPACITY;
        if (m_count < CAPACITY) m_count++;
    }

    const RawSample& get(int idx) const {
        return m_samples[idx % CAPACITY];       // ← 潜在问题: 当 buffer 未满时
    }                                            //   idx >= m_count 会读到垃圾数据

    int count() const { return m_count; }
};

// L1: 原始采样
RawSample sampleChannel(int ch, int ts) {
    return {ch, std::sin(ch * 0.7 + ts * 0.001) * 100.0, ts};
}

// L2: 填入缓冲区
void fillBuffer(RingBuffer &buf, int startCh, int count) {
    int ts = 0;
    for (int i = 0; i < count; ++i) {
        buf.push(sampleChannel(startCh + i, ts));
        ts += 50;
    }
}

// L3: 计算通道平均值 — Bug藏在这里!
//     计算平均值时错误地使用了 count-1 作为除数
double calculateChannelAverage(const RingBuffer &buf, int ch, int samples) {
    double sum = 0.0;
    for (int i = 0; i < samples; ++i) {
        const RawSample &s = buf.get(i);        // ← get() 可能返回未初始化的数据
        sum += s.value;
    }
    // Bug: 应该是 samples, 不是 samples - 1
    // 当 samples == 1 时, 除数为 0 !
    return sum / (samples - 1);                  // ← 潜在的除零错误
}

// L4: 生成校准表 — 会进一步放大错误
std::vector<double> generateCalibrationTable(RingBuffer &buf) {
    std::vector<double> table;
    for (int ch = 0; ch < 10; ++ch) {
        double avg = calculateChannelAverage(buf, ch, 1); // ← 只取 1 个样本!
        table.push_back(avg);
    }
    return table;
}

// L5: 用校准表校正读数 — 使用了越界的索引
double applyCalibration(double rawValue, int channel,
                        const std::vector<double> &calibTable) {
    // Bug: 没有检查 channel 是否在 calibTable 范围内!
    // 当 channel >= calibTable.size() 时越界
    return rawValue - calibTable.at(channel);     // ← std::vector::at() 会抛异常
}                                                  //   或 operator[] 会越界

// L6: 顶层业务入口
double processReading(RingBuffer &buf, double rawVal, int channel) {
    auto calib = generateCalibrationTable(buf);   // 校准表可能包含 NaN/Inf
    return applyCalibration(rawVal, channel, calib);
}

} // namespace

void MainWindow::debugCorruptedData()
{
    RingBuffer buf;

    // 只填 3 个样本 (buffer 容量 16, 大量槽位是空的/未初始化)
    fillBuffer(buf, 0, 3);

    // 请求校正 channel 5, 但校准表只有 10 个条目且大部分是垃圾数据
    // generateCalibrationTable 调用 calculateChannelAverage 时
    // samples=1 → 除数为 samples-1=0 → Inf/NaN 进入 calibTable
    volatile double result = processReading(buf, 75.5, 5);
    Q_UNUSED(result);

    // 【GDB 教学步骤】
    // 1. 崩溃后 → bt full 7      (查看完整 7 层调用栈)
    //           → frame 7         (最顶层 processReading)
    //           → info args       (查看参数)
    //           → frame 6 → frame 0 (逐层向下检查)
    //
    // 2. 在中间层设置条件断点:
    //    break mainwindow.cpp:XXX if samples == 1
    //    (calculateChannelAverage 中, 当 samples==1 时停下)
    //    → print samples → 发现 1
    //    → print (samples-1) → 发现 0 (除零!)
    //
    // 3. 检查数据流:
    //    frame where calculateChannelAverage
    //    → print buf.m_count    (3, 只有 3 个有效样本)
    //    → print buf.m_samples@16 (16 个槽位, 13 个是垃圾)
    //
    // 4. 高级技巧 — 反向追踪:
    //    (如果 GDB 支持 record/reverse)
    //    record full → continue (崩溃) → reverse-step → 逐步回退
    //
    // 【根因链】
    //   fillBuffer 只填了 3 个 → RingBuffer 大部分未初始化
    //   → generateCalibrationTable 传 samples=1
    //   → calculateChannelAverage 除以 (samples-1) = 0
    //   → calibTable 中混入 Inf/NaN
    //   → applyCalibration 使用 calibTable.at(channel) 可能越界
    //
    // 【修复】
    //   1. calculateChannelAverage: assert(samples > 1) 或 if (samples<=1) return 0;
    //   2. RingBuffer::get(): assert(idx < m_count)
    //   3. applyCalibration(): if (channel >= calibTable.size()) return rawValue;
}

// ======================================================================
// 场景5: 除零错误 — 信号处理
// Bug 类型: Division by Zero → SIGFPE (某些平台)
//
// 模拟: 运行时根据外部输入计算除数, 特殊输入导致除数为 0。
//       SIGFPE 信号的处理和普通 segfault 不同。
//
// 覆盖 GDB: signal / handle / info float / info all-registers / 条件断点
// ======================================================================

namespace {

// 模拟一个复杂的数学计算链
double computeInverseMatrixCondition(const std::vector<double> &row) {
    double determinant = 0.0;
    // 计算 2x2 矩阵的行列式
    if (row.size() >= 2) {
        determinant = row[0] * row[3] - row[1] * row[2];
    }
    // 如果 determinant 接近 0, 矩阵是奇异的 → 1/det → Inf/崩溃
    return 1.0 / determinant;                     // ← 除零点: determinant == 0
}

// 构造一个恒等矩阵但传入错误的维度信息
double computeEigenvalueRatio(const std::vector<double> &matrix,
                               int cols, int rowIdx) {
    // Bug: 把 cols 当成 rows 使用, 导致计算的行列式值不对
    double trace = 0.0;
    for (int i = 0; i < cols; ++i) {
        trace += matrix.at(i * cols + i);
    }

    // 提取子矩阵
    std::vector<double> subMatrix = {
        matrix.at(0),     matrix.at(1),
        matrix.at(cols),  matrix.at(cols + 1)
    };

    double cond = computeInverseMatrixCondition(subMatrix);
    return trace * cond;
}

} // namespace

void MainWindow::debugDivByZero()
{
    // 构造一个看起来无害的 2x2 单位矩阵
    //   [1  0]
    //   [0  1]
    std::vector<double> identity = {1.0, 0.0, 0.0, 1.0};

    // 但传入 cols=1 (错误!) — 相当于告诉函数这是 1 列矩阵
    // 这导致 subMatrix = {1.0, 0.0, 0.0, 0.0}
    // → determinant = 1.0*0.0 - 0.0*0.0 = 0.0
    // → 1.0 / 0.0 → SIGFPE 或 Inf
    volatile double ratio = computeEigenvalueRatio(identity, 1, 0);
    Q_UNUSED(ratio);

    // 【GDB 教学步骤】
    // 1. 如果程序因为 SIGFPE 信号停止:
    //    info signal SIGFPE            (查看 SIGFPE 的处理方式)
    //    handle SIGFPE stop            (确保收到信号时停止)
    //
    // 2. 崩溃后:
    //    bt                            (调用栈)
    //    frame 0 → info locals         (determinant = 0.0)
    //    print determinant             (确认是 0.0)
    //    print (1.0 / 0.0)             (GDB 会显示 Inf)
    //    info float                    (查看浮点寄存器/状态)
    //
    // 3. 如果不崩溃 (某些 CPU/OS 允许浮点除零, 结果为 Inf/NaN):
    //    在 computeInverseMatrixCondition 设置断点:
    //    break mainwindow.cpp:XXX if determinant == 0.0
    //    → 当 divisor 为 0 时自动停下
    //
    // 4. 追踪数据流:
    //    frame 2 → print identity      (原始矩阵 {1,0,0,1})
    //    frame 1 → print cols          (1 ← 错误!)
    //    → cols 应该是 2, 传入 1 导致提取了错误的子矩阵
    //
    // 【根因】computeEigenvalueRatio 收到 cols=1, 构造出奇异子矩阵
    //         行列式为 0 → 除零
    // 【修复】在 computeInverseMatrixCondition 入口检查:
    //         if (std::abs(determinant) < 1e-10) return INFINITY;

    // 额外提示：info sharedlibrary 可以查看加载的 .so/.dll
    //          info proc mappings 可以查看进程内存映射
}
