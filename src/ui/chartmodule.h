#ifndef CHARTMODULE_H
#define CHARTMODULE_H

/**
 * @file    chartmodule.h
 * @brief   图表可视化模块（UI 层）— QCustomPlot + QML 配置栏
 *
 * 【按项目资料 3.6.5 / 5.7 实现】
 *   - 绘图库：QCustomPlot 2.1.0（QCustomPlot / QCPGraph）
 *   - 配置栏：QQuickWidget 加载 ChartConfig.qml
 *   - 数据解析：JSON / CSV / SSV / 自定义分隔符 / 正则 / 纯数字
 *   - 滚动窗口：默认保留最近 500 个点
 *   - 24 色方案：固定调色板 + 不同线型/散点样式
 *   - 鼠标追踪：QCPItemTracer + QCPItemText 浮动标签
 *   - 时间轴：QCPAxisTickerDateTime（时:分:秒）
 *   - 导出：savePng() / savePdf()
 *
 * 【小白课堂：为什么不用 Qt Charts 了？】
 *   资料 3.6.5 明确写的是 QCustomPlot，且要求 QCPItemTracer、QCPAxisTickerDateTime
 *   这些 Qt Charts 没有对应物的能力。所以这一版严格按资料换成 QCustomPlot。
 *
 * ============================================================================
 * 【小白课堂：整个图表模块是怎么跑起来的？一图看懂】
 * ============================================================================
 *
 *   步骤 1  其他模块收到数据（比如 UDP 收到 "23.5"）
 *              │
 *              │  通过 Qt 的"信号 → 槽"机制调用 feedData()
 *              ▼
 *   步骤 2  ChartModule::feedData()
 *              │
 *              │  调用 parseValue() 把文字变成数字
 *              │  例："23.5" → 23.5；"1,2,3" → 取第 0 列 = 1
 *              │  解析失败（比如 "hello"）就丢弃，不画
 *              ▼
 *   步骤 3  addDataPoint()
 *              │
 *              │  把 (时间, 数字) 这一对数据存进 m_data（最多保留 500 个）
 *              │  然后告诉 QCPGraph："用这些点画一条线"
 *              ▼
 *   步骤 4  QCustomPlot 控件把曲线画到屏幕上
 *              │
 *              │  鼠标移上去 → onMouseMove() 显示浮动数值标签
 *              ▼
 *   用户看到的曲线
 *
 *   一句话总结：图表自己不产生数据，它只是"别人给什么就画什么"的显示器。
 */

#include <QWidget>
#include <QQuickWidget>
#include <QMap>
#include <QVector>
#include <QPointF>
#include <QByteArray>
#include <QString>
#include <QVariantMap>
#include <QColor>
#include <QPen>

#include "qcustomplot.h"   // 第三方单文件绘图库（已复制到 src/ui）

class ChartModule : public QWidget
{
    Q_OBJECT
    // ↑ Q_OBJECT 是 Qt 的"魔法开关"：写上它，这个类才能用
    //   信号(signals) / 槽(slots) / 属性(Q_PROPERTY) 这些 Qt 特性。
    //   没有它，下面所有 NOTIFY 信号和 QML 绑定都不会工作。

    // ------------------------------------------------------------------------
    // 【小白课堂：Q_PROPERTY 是什么？】
    //   它是给 QML 用的"遥控器按钮"。写一行 Q_PROPERTY，QML 里就能直接：
    //      读： var f = module.format      → 自动调用 C++ 的 format()
    //      写： module.format = 2          → 自动调用 C++ 的 setFormat(2)
    //      监听：Connections { onFormatChanged: ... } → C++ 发信号时自动触发
    //
    //   括号里四个参数的含义：
    //      int format    → 属性类型是 int，名字叫 format
    //      READ format   → 读它时调用 format() 函数
    //      WRITE setFormat → 写它时调用 setFormat() 函数
    //      NOTIFY formatChanged → 值变了就发这个信号，通知 QML 刷新界面
    //
    //   为什么需要这套机制？因为 QML（界面）和 C++（逻辑）是两种语言，
    //   Q_PROPERTY 就是它们之间的"翻译官"。
    // ------------------------------------------------------------------------
    // QML 的 ChartConfig.qml 通过下面这些属性读写配置
    Q_PROPERTY(int format READ format WRITE setFormat NOTIFY formatChanged)
    Q_PROPERTY(QString jsonKeyPath READ jsonKeyPath WRITE setJsonKeyPath NOTIFY jsonKeyPathChanged)
    Q_PROPERTY(QString delimiter READ delimiter WRITE setDelimiter NOTIFY delimiterChanged)
    Q_PROPERTY(int column READ column WRITE setColumn NOTIFY columnChanged)
    Q_PROPERTY(QString pattern READ pattern WRITE setPattern NOTIFY patternChanged)
    Q_PROPERTY(int maxPoints READ maxPoints WRITE setMaxPoints NOTIFY maxPointsChanged)
    Q_PROPERTY(int seriesCount READ seriesCount NOTIFY seriesChanged)

public:
    explicit ChartModule(QWidget *parent = nullptr);
    ~ChartModule() override;

    // 【小白课堂：枚举（enum）是什么？】
    //   给数字起个人话名字，避免代码里到处是 0/1/2 这种"魔法数字"。
    //   Auto=0, Json=1, Csv=2 ... 用户在 QML 下拉框选"JSON"，传进来的就是 1。
    //   Q_ENUM(Format) 让 QML 也能认识这些名字。
    enum Format { Auto = 0, Json, Csv, Ssv, Custom, Regex, Number };
    Q_ENUM(Format)

    int format() const { return m_format; }
    QString jsonKeyPath() const { return m_jsonKeyPath; }
    QString delimiter() const { return m_delimiter; }
    int column() const { return m_column; }
    QString pattern() const { return m_pattern; }
    int maxPoints() const { return m_maxPoints; }
    int seriesCount() const { return m_series.size(); }

public slots:
    // ------------------------------------------------------------------------
    // 【小白课堂：为什么有两个同名的 feedData？】
    //   这叫"函数重载"：名字一样，但参数类型不同，C++ 会自动选对应的那个。
    //   就像"喂数据"有两个窗口：
    //
    //   窗口 A：feedData(QByteArray) —— 只给一堆原始字节（如 "23.5"）
    //            Serial/TCP/UDP/HTTP 走这里。没有来源信息，所有数据画成一条线。
    //
    //   窗口 B：feedData(QVariantMap) —— 给一个"带标签的包裹"
    //            MQTT 走这里，包裹里写着 topic=xxx、payload=23.5、time=xxx。
    //            图表看到 topic 不同，就分成不同颜色的曲线。
    //
    //   QVariantMap 可以理解成"字典"：{"topic": "sensors/temp", "payload": "23.5"}
    // ------------------------------------------------------------------------
    // 来自各通信模块的原始字节数据
    void feedData(const QByteArray &data);
    // 来自 MQTT 的结构化数据（含 topic），按 Topic 分系列
    void feedData(const QVariantMap &map);
    void clearData();
    // 【修复】导出改为无参：函数内部弹“另存为”对话框让用户自己选保存位置。
    // 原来由 QML 传固定的 "chart.png" 相对路径，文件会落到进程工作目录，
    // 用户既看不到也找不到，看起来就像“不能导出”。
    void exportToPng();
    void exportToPdf();

    void setFormat(int format);
    void setJsonKeyPath(const QString &path);
    void setDelimiter(const QString &delimiter);
    void setColumn(int column);
    void setPattern(const QString &pattern);
    void setMaxPoints(int count);

signals:
    void formatChanged();
    void jsonKeyPathChanged();
    void delimiterChanged();
    void columnChanged();
    void patternChanged();
    void maxPointsChanged();
    void seriesChanged();

private slots:
    // 鼠标在图上移动时更新追踪器和浮动标签
    // QCustomPlot 的 mouseMove 信号只带 event，坐标需自己从像素换算
    void onMouseMove(QMouseEvent *event);

private:
    void setupQmlUi();
    void setupPlot();
    void applyTheme(bool night);
    void updateAxes();

    // 资料 3.6.5：24 色方案，不同索引配不同颜色/线型/散点
    static QColor paletteColor(int index);
    static QCPGraph::LineStyle paletteLineStyle(int index);
    static QCPScatterStyle paletteScatterStyle(int index);

    QCPGraph *ensureSeries(const QString &name);
    double parseValue(const QByteArray &data, QString *seriesName = nullptr) const;
    // 资料 3.6.5：addDataPoint(series, time, value)，time 是 Unix 秒
    void addDataPoint(const QString &series, double time, double value);

    // ------------------------------------------------------------------------
    // 【小白课堂：下面这些指针都是"部件"】
    //   整个图表页 = 上面一条配置栏 + 下面一块绘图区，像积木一样拼起来。
    // ------------------------------------------------------------------------
    QQuickWidget *m_configBar = nullptr;  // 上方配置栏（用 QML 画的那一排输入框）
    QCustomPlot  *m_plot = nullptr;       // 下方绘图区（QCustomPlot 提供的画布）

    // 鼠标追踪的两个小部件：一个红圈 + 一个文字气泡
    // QCPItemTracer / QCPItemText 由 m_plot 拥有（父子关系），析构时自动释放，
    // 所以我们不用手动 delete，写了反而会重复释放导致崩溃。
    QCPItemTracer *m_tracer = nullptr;      // 跟着最近数据点走的红圈
    QCPItemText   *m_tracerLabel = nullptr; // 红圈旁边显示"时间 数值"的气泡

    // ------------------------------------------------------------------------
    // 【小白课堂：这两个容器是图表的"记忆"】
    //   QMap<键, 值> 就像字典：用"系列名"当键，能快速找到对应的东西。
    //
    //   m_data  —— 存原始数据。例：
    //       "sensors/temp" → [(10点,23.5), (11点,24.1), (12点,22.8)]
    //       "sensors/hum"  → [(10点,60),   (11点,61)]
    //
    //   m_series —— 存画图的"笔"（QCPGraph）。每个系列一支笔，
    //       颜色/线型都不同。由 ensureSeries() 按需创建。
    //
    //   为什么要两份？m_data 是"账本"（记数字），m_series 是"画笔"（负责显示）。
    //   分开存才能做到：清空时只清账本和画笔，不影响别的。
    // ------------------------------------------------------------------------
    QMap<QString, QCPGraph *> m_series;              // 系列名 → 曲线
    QMap<QString, QVector<QPointF>> m_data;          // 系列名 → (时间, 数值) 点集

    // ------------------------------------------------------------------------
    // 【小白课堂：这些是"解析规则"的配置项】
    //   用户在上方配置栏改的下拉框/输入框，最终存到这几个变量里。
    //   parseValue() 收到数据时，就按这里的规则把文字变成数字。
    // ------------------------------------------------------------------------
    int     m_format = Auto;                              // 解析格式，默认"自动识别"
    QString m_jsonKeyPath = QStringLiteral("value");     // JSON 取哪个字段，默认 value
    QString m_delimiter = QStringLiteral(",");           // CSV 分隔符，默认逗号
    int     m_column = 0;                                 // 取第几列，默认第 0 列
    QString m_pattern;                                    // 正则表达式（用户自己填）
    int     m_maxPoints = 500;                            // 滚动窗口大小：只保留最近 500 个点
};

#endif // CHARTMODULE_H
