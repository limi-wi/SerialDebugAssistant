#include "chartmodule.h"
#include "thememanager.h"
#include "languagemanager.h"

#include <QQuickItem>
#include <QQmlContext>
#include <QQmlEngine>   // retranslate() 需要完整定义，不能只靠前置声明
#include <QQmlError>
#include <QVBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QRegularExpression>
#include <QDateTime>
#include <QMouseEvent>
#include <QDebug>
#include <QFileDialog>    // 【修复】“另存为”对话框：让用户自己挑保存位置
#include <QMessageBox>   // 【修复】导出成功/失败的提示框
#include <QDir>
#include <cmath>
#include <limits>

/**
 * 【小白课堂：Q_INIT_RESOURCE 是干什么的？】
 *   QML 文件被编进了静态库 UI.lib 的 qrc 资源里。
 *   MinGW 下静态库里的资源不会自动注册，必须手动调用 Q_INIT_RESOURCE(udp)，
 *   否则 setSource("qrc:/qml/ChartConfig.qml") 会加载失败。
 *
 *   打个比方：qrc 是把 QML 文件"打包塞进 exe"的压缩包，
 *   Q_INIT_RESOURCE 就是"告诉程序去哪解压这个包"。少了它，界面一片空白。
 */
ChartModule::ChartModule(QWidget *parent)
    : QWidget(parent)
{
    // 第 0 步：注册资源包（见上面的说明），必须最先做
    Q_INIT_RESOURCE(udp);

    // 第 1 步：准备一个"上下排列"的布局容器（QVBoxLayout = 竖着排队）
    //   我们要把界面做成上下两块：上面配置栏，下面曲线区
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(4, 4, 4, 4);   // 四周留 4 像素边距，别贴边
    layout->setSpacing(4);                    // 两块之间留 4 像素空隙

    // 第 2 步：造上面那块（QML 写的配置栏）和下面那块（C++ 写的曲线区）
    setupQmlUi();   // 上方：QML 配置栏（格式、JSON路径、点数等输入框）
    setupPlot();    // 下方：QCustomPlot 曲线区（真正画图的画布）

    // 第 3 步：按当前主题（日间/夜间）给画布上色
    applyTheme(ThemeManager::instance()->currentTheme() == ThemeManager::Night);

    // 第 4 步：订阅"主题变了"这个信号。
    // 【小白课堂：connect 是什么？】
    //   connect(谁发出, 什么信号, 谁接收, 收到后做什么)
    //   下面这句意思是：主题管理器一喊"themeChanged"，就执行大括号里的代码。
    //   大括号里的 [this](...) {...} 叫"Lambda 表达式"，可以理解成
    //   "临时写一个小函数，信号触发时就跑它"。
    connect(ThemeManager::instance(), &ThemeManager::themeChanged, this,
            [this](ThemeManager::Theme t) {
                applyTheme(t == ThemeManager::Night);              // 画布换色
                if (QQuickItem *r = m_configBar->rootObject()) {
                    r->setProperty("nightMode", t == ThemeManager::Night); // 配置栏换色
                }
            });

    // 第 5 步：订阅"语言变了"信号，让 QML 里的文字也重新翻译一遍
    connect(LanguageManager::instance(), &LanguageManager::languageChanged,
            this, [this]() {
                if (m_configBar->engine()) m_configBar->engine()->retranslate();
            });
}

ChartModule::~ChartModule() = default;

// ============================================================================
// QML 配置栏：和原来一样，只负责编辑解析参数
// ============================================================================
// 【小白课堂：QQuickWidget 是什么？】
//   它是一个"能把 QML 界面嵌进普通 C++ 窗口"的控件。
//   本项目大多数界面是 C++ 写的，但配置栏用 QML 写更省事，
//   QQuickWidget 就是把这两种界面拼在一起的胶水。
void ChartModule::setupQmlUi()
{
    m_configBar = new QQuickWidget(this);
    // SizeRootObjectToView = 让 QML 根元素自动填满这个控件
    m_configBar->setResizeMode(QQuickWidget::SizeRootObjectToView);
    // 横向可以拉伸、纵向固定高度（配置栏不需要太高）
    m_configBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_configBar->setFixedHeight(190);

    // 【关键中的关键】把 C++ 的 this（也就是 ChartModule 自己）起个外号叫 "module"，
    // 放进 QML 的运行环境里。这样 ChartConfig.qml 里写 module.format 时，
    // QML 就知道是在读 C++ 的 format 属性了。
    //
    // ⚠️ 顺序不能反！必须先 setContextProperty 注册，再 setSource 加载 QML。
    //    反过来 QML 加载时找不到 module，输入框会全部读不到值。
    m_configBar->rootContext()->setContextProperty(QStringLiteral("module"), this);
    m_configBar->setSource(QUrl(QStringLiteral("qrc:/qml/ChartConfig.qml")));

    // QML 出错时打印到应用程序输出，方便排查
    connect(m_configBar, &QQuickWidget::statusChanged,
            this, [this](QQuickWidget::Status status) {
                if (status == QQuickWidget::Error) {
                    for (const QQmlError &e : m_configBar->errors())
                        qWarning() << "Chart QML 错误:" << e.toString();
                }
            });

    if (QQuickItem *root = m_configBar->rootObject()) {
        const int h = static_cast<int>(root->implicitHeight());
        if (h > 0) m_configBar->setFixedHeight(h);
        root->setProperty("nightMode",
            ThemeManager::instance()->currentTheme() == ThemeManager::Night);
    }

    static_cast<QVBoxLayout *>(layout())->addWidget(m_configBar);
}

// ============================================================================
// QCustomPlot 绘图区：替换掉原来的 QChartView
// ============================================================================
// 【小白课堂：QCustomPlot 是什么？】
//   一个画曲线的第三方控件（源码就放在 src/ui/qcustomplot.h/.cpp）。
//   核心概念只有三个：
//     QCustomPlot —— 整块画布（包含坐标轴、图例、网格）
//     QCPGraph    —— 画布上的"一条曲线"，类似 Excel 里的一个数据系列
//     QCPItem     —— 画布上的"小贴纸"，比如红圈(Tracer)、文字气泡(Text)
//   把曲线 addGraph() 加到画布上，再 setData() 喂数据，它就画出来了。
void ChartModule::setupPlot()
{
    m_plot = new QCustomPlot(this);

    // 允许鼠标拖拽平移、滚轮缩放、点击选中曲线
    // 用 | 符号把多个选项"拼"在一起，表示这些操作全都允许
    m_plot->setInteractions(QCP::iRangeDrag | QCP::iRangeZoom | QCP::iSelectPlottables);
    m_plot->axisRect()->setupFullAxesBox(true);  // 四边都画上坐标轴（上下左右）
    m_plot->legend->setVisible(true);            // 显示图例（每条曲线旁边的小标签）

    // 【资料 5.7.2】X 轴用日期时间刻度，显示“时:分:秒”
    QSharedPointer<QCPAxisTickerDateTime> timeTicker(new QCPAxisTickerDateTime);
    timeTicker->setDateTimeFormat(QStringLiteral("hh:mm:ss"));
    m_plot->xAxis->setTicker(timeTicker);
    m_plot->xAxis->setLabel(QStringLiteral("时间"));
    m_plot->yAxis->setLabel(QStringLiteral("数值"));

    const double now = QDateTime::currentDateTime().toSecsSinceEpoch();
    m_plot->xAxis->setRange(now - 10, now + 10);
    m_plot->yAxis->setRange(-1, 1);

    // 【资料 3.6.5】鼠标追踪器：红色空心圆 + 浮动文字标签
    // 效果：鼠标在图上移动时，红圈自动贴到"离鼠标最近的数据点"，
    //      旁边气泡显示那个点的"时间和数值"。就像 Excel 的悬停提示。
    m_tracer = new QCPItemTracer(m_plot);
    m_tracer->setStyle(QCPItemTracer::tsCircle);
    m_tracer->setPen(QPen(Qt::red, 1));
    m_tracer->setBrush(Qt::NoBrush);
    m_tracer->setSize(8);
    m_tracer->setVisible(false);

    m_tracerLabel = new QCPItemText(m_plot);
    m_tracerLabel->position->setType(QCPItemPosition::ptPlotCoords);
    m_tracerLabel->position->setAxes(m_plot->xAxis, m_plot->yAxis);
    m_tracerLabel->setPositionAlignment(Qt::AlignLeft | Qt::AlignBottom);
    m_tracerLabel->setPadding(QMargins(4, 3, 4, 3));
    m_tracerLabel->setBrush(QColor(255, 255, 255, 230));
    m_tracerLabel->setPen(QPen(Qt::gray));
    m_tracerLabel->setVisible(false);

    connect(m_plot, &QCustomPlot::mouseMove, this, &ChartModule::onMouseMove);

    static_cast<QVBoxLayout *>(layout())->addWidget(m_plot, 1);
}

// ============================================================================
// 【资料 3.6.5】24 色方案：颜色 + 线型 + 散点样式都按索引循环
// ============================================================================
// 【小白课堂：为什么要 24 色 + 线型 + 散点三重区分？】
//   资料要求最多同时显示 24 条曲线。光靠颜色，人眼很难分清 24 种相近的色，
//   所以再叠加"线型"（实线/阶梯线/脉冲线）和"散点形状"（圆/方/菱形...），
//   这样即使打印成黑白，也能靠线型和点形状区分开。
//   下面的函数都用 index（第几条曲线）当编号，按编号循环取不同的样式。
QColor ChartModule::paletteColor(int index)
{
    // 24 种区分度较高的颜色（教学用固定调色板）
    // static = 只初始化一次，避免每次调用都重新造 24 个颜色对象（省性能）
    static const QVector<QColor> palette = {
        QColor("#0078D4"), QColor("#D13438"), QColor("#107C10"), QColor("#7661C1"),
        QColor("#F7630C"), QColor("#00BCF2"), QColor("#FFB900"), QColor("#E81123"),
        QColor("#038387"), QColor("#8764B8"), QColor("#00B294"), QColor("#FF4343"),
        QColor("#004B50"), QColor("#68217A"), QColor("#498205"), QColor("#C239B3"),
        QColor("#0063B1"), QColor("#E3008C"), QColor("#0E6B5B"), QColor("#8C8C8C"),
        QColor("#B4009E"), QColor("#237386"), QColor("#A4262C"), QColor("#5C2E91")
    };
    return palette.at(((index % palette.size()) + palette.size()) % palette.size());
}

QCPGraph::LineStyle ChartModule::paletteLineStyle(int index)
{
    // 5 种线型循环，配合颜色让 24 条曲线更容易区分
    static const QVector<QCPGraph::LineStyle> styles = {
        QCPGraph::lsLine, QCPGraph::lsStepLeft, QCPGraph::lsStepRight,
        QCPGraph::lsStepCenter, QCPGraph::lsImpulse
    };
    return styles.at(index % styles.size());
}

QCPScatterStyle ChartModule::paletteScatterStyle(int index)
{
    // 散点形状也循环：无/圆/方/菱形/十字/加号/三角
    static const QVector<QCPScatterStyle::ScatterShape> shapes = {
        QCPScatterStyle::ssNone,   QCPScatterStyle::ssCircle,
        QCPScatterStyle::ssSquare, QCPScatterStyle::ssDiamond,
        QCPScatterStyle::ssCross,  QCPScatterStyle::ssPlus,
        QCPScatterStyle::ssTriangle
    };
    const QColor c = paletteColor(index);
    return QCPScatterStyle(shapes.at(index % shapes.size()),
                           QPen(c), QBrush(c), 5);
}

// 【小白课堂：ensureSeries 是干什么的？】
//   "ensure" 是"确保存在"的意思。逻辑是：
//     1. 如果这个名字的曲线已经有了 → 直接返回现成的（不重复创建）
//     2. 如果没有 → 新建一支"画笔"（QCPGraph），配好颜色/线型/散点
//   这样每个 Topic 第一次来数据时建一条线，之后的数据都往这条线上加。
QCPGraph *ChartModule::ensureSeries(const QString &name)
{
    // 先查账本：这个名字已经有曲线了吗？有就直接用
    if (auto *graph = m_series.value(name, nullptr))
        return graph;

    // 【资料 5.7.2】最多 24 条曲线，超出后不再新增，复用第一条
    // （防止 Topic 太多把画布塞爆）
    if (m_series.size() >= 24)
        return m_series.first();

    // 在画布上新增一条曲线，绑定到 x/y 坐标轴
    QCPGraph *graph = m_plot->addGraph(m_plot->xAxis, m_plot->yAxis);
    graph->setName(name);

    const int index = m_series.size();
    const QColor color = paletteColor(index);
    graph->setPen(QPen(color, 2));
    graph->setLineStyle(paletteLineStyle(index));
    graph->setScatterStyle(paletteScatterStyle(index));

    m_series.insert(name, graph);
    return graph;
}

// ============================================================================
// 【资料 5.7.1】多格式解析：JSON → CSV → SSV → 自定义 → 正则 → 纯数字
// ============================================================================
// 【小白课堂：这个函数是整个图表最核心的"翻译官"】
//   输入：一串收到的原始字节（比如 "23.5" 或 "{\"value\":23.5}"）
//   输出：一个 double 数字（23.5）；解析不了就返回 NaN（Not a Number，非数字）
//
//   为什么要这么麻烦？因为设备发来的数据格式五花八门，图表只认数字，
//   所以要先按用户选的格式把"文字"翻译成"数字"。
//
//   各种格式举例（假设用户在配置栏选了对应格式）：
//     纯数字  "23.5"              → 23.5
//     JSON    {"value":23.5}      → 23.5（取 JSON 路径 value 字段）
//     CSV     "1,2,3"             → 取第 0 列 = 1（列号可在配置栏改）
//     空白分隔 "23.5 60"          → 取第 0 个 = 23.5
//     自定义   "23.5|60"          → 用 | 分割后取第 0 个
//     正则     用 "(-?\d+)" 匹配  → 抓第一个括号里的内容
//     Auto    自动猜：以 { 开头当 JSON，含逗号当 CSV，含空格当 SSV，否则当纯数字
//
//   返回 NaN 时，调用方 feedData() 会直接 return，不画这个点。
double ChartModule::parseValue(const QByteArray &raw, QString *seriesName) const
{
    // 字节数组 → 字符串，并去掉首尾空白（trimmed）
    const QString text = QString::fromUtf8(raw).trimmed();
    if (text.isEmpty())
        return std::numeric_limits<double>::quiet_NaN();  // 空内容 = 无效

    // 如果用户选的是"自动识别"，先根据内容特征猜一个具体格式
    int effectiveFormat = m_format;
    if (effectiveFormat == Auto) {
        if (text.startsWith(QLatin1Char('{')))
            effectiveFormat = Json;
        else if (text.contains(QLatin1Char(',')))
            effectiveFormat = Csv;
        else if (text.contains(QRegularExpression(QStringLiteral("\\s"))))
            effectiveFormat = Ssv;
        else
            effectiveFormat = Number;
    }

    bool ok = false;
    double value = std::numeric_limits<double>::quiet_NaN();

    switch (effectiveFormat) {
    case Json: {
        const auto doc = QJsonDocument::fromJson(raw);
        if (doc.isNull()) break;
        QJsonValue current = doc.isObject() ? QJsonValue(doc.object())
                                            : QJsonValue(doc.array());
        // 支持 data.sensor1.temp 这样的路径钻取
        for (const auto &part : m_jsonKeyPath.split(QLatin1Char('.'), Qt::SkipEmptyParts)) {
            if (current.isObject()) {
                current = current.toObject().value(part);
                ok = true;
            } else if (current.isArray()) {
                const auto arr = current.toArray();
                const int idx = part.toInt(&ok);
                if (!ok || idx < 0 || idx >= arr.size()) { ok = false; break; }
                current = arr.at(idx);
            } else {
                ok = false;
                break;
            }
        }
        if (!ok) break;
        if (current.isArray()) {
            const auto arr = current.toArray();
            if (!arr.isEmpty()) current = arr.first();
        }
        if (current.isString())
            value = current.toString().toDouble(&ok);
        else if (current.isDouble()) {
            value = current.toDouble();
            ok = true;
        } else if (current.isBool()) {
            value = current.toBool() ? 1.0 : 0.0;
            ok = true;
        }
        if (seriesName && ok) *seriesName = m_jsonKeyPath;
        break;
    }
    case Csv:
    case Ssv:
    case Custom: {
        QStringList parts;
        if (effectiveFormat == Csv)
            parts = text.split(QLatin1Char(','), Qt::KeepEmptyParts);
        else if (effectiveFormat == Ssv)
            parts = text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        else if (!m_delimiter.isEmpty())
            parts = text.split(m_delimiter, Qt::KeepEmptyParts);

        if (m_column >= 0 && m_column < parts.size()) {
            value = parts.at(m_column).trimmed().toDouble(&ok);
            if (seriesName && ok) *seriesName = QStringLiteral("col%1").arg(m_column);
        }
        break;
    }
    case Regex: {
        if (!m_pattern.isEmpty()) {
            const QRegularExpression re(m_pattern);
            const auto match = re.match(text);
            if (match.hasMatch() && match.lastCapturedIndex() >= 1)
                value = match.captured(1).toDouble(&ok);
        }
        break;
    }
    case Number:
    default:
        value = text.toDouble(&ok);
        break;
    }

    return ok ? value : std::numeric_limits<double>::quiet_NaN();
}

// ============================================================================
// 数据点管理：滚动窗口 500 点 + 延迟重绘
// ============================================================================
// 【小白课堂：什么是"滚动窗口"？】
//   图表不可能无限存数据（存几年会内存爆炸），所以只保留最近 500 个点。
//   新来一个点、总数超过 500，就把最老的那个删掉——像滑动窗口一样往前挪。
//   用户可以在配置栏的"点数"里改这个上限（10~20000）。
void ChartModule::addDataPoint(const QString &series, double time, double value)
{
    // m_data[series] 会自动创建该系列的点集（如果还没有的话）
    auto &points = m_data[series];
    // QPointF(x, y)：x 是时间，y 是数值，正好对应图表的横轴和纵轴
    points.append(QPointF(time, value));
    // 超出上限就从头删（removeFirst = 删最老的点）
    while (points.size() > m_maxPoints)
        points.removeFirst();

    QCPGraph *graph = ensureSeries(series);
    QVector<double> keys, values;
    keys.reserve(points.size());
    values.reserve(points.size());
    for (const auto &pt : points) {
        keys.append(pt.x());
        values.append(pt.y());
    }
    graph->setData(keys, values, true);   // 已按时间排序

    updateAxes();
    emit seriesChanged();

    // 【资料 5.7.2】延迟重绘：多次数据到达只重画一次，避免频繁刷新
    // 【小白课堂：为什么要"延迟"重绘？】
    //   如果每来一个点都立刻重画整张图，数据来得快时（比如 1 秒 100 条），
    //   程序会忙于重画而卡住。rpQueuedReplot 的意思是"排队重画"：
    //   先把请求记下来，等空闲时统一画一次，界面就流畅了。
    m_plot->replot(QCustomPlot::rpQueuedReplot);
}

void ChartModule::updateAxes()
{
    bool first = true;
    double minX = 0, maxX = 0, minY = -1, maxY = 1;
    for (auto it = m_data.constBegin(); it != m_data.constEnd(); ++it) {
        for (const auto &pt : it.value()) {
            if (first) {
                minX = maxX = pt.x();
                minY = maxY = pt.y();
                first = false;
            } else {
                minX = qMin(minX, pt.x()); maxX = qMax(maxX, pt.x());
                minY = qMin(minY, pt.y()); maxY = qMax(maxY, pt.y());
            }
        }
    }
    if (first) {
        const double now = QDateTime::currentDateTime().toSecsSinceEpoch();
        minX = now - 10; maxX = now + 10;
    }
    if (qFuzzyCompare(maxX, minX)) maxX = minX + 1;
    if (qFuzzyCompare(maxY, minY)) { minY -= 1; maxY += 1; }
    const double padY = (maxY - minY) * 0.1;

    m_plot->xAxis->setRange(minX, maxX);
    m_plot->yAxis->setRange(minY - padY, maxY + padY);
}

// 【窗口 A】只收到原始字节时走这里（Serial/TCP/UDP/HTTP）
// 因为没有来源信息，统一归到默认系列 "series"，画成一条线。
void ChartModule::feedData(const QByteArray &data)
{
    QString name;   // 解析过程中可能被填上系列名（比如 JSON 路径）
    const double value = parseValue(data, &name);
    // NaN = 解析失败（比如收到 "hello"），直接丢弃，不画
    if (std::isnan(value)) return;

    // 用当前时间当横轴坐标（Unix 秒：从 1970 年到现在过了多少秒）
    const double now = QDateTime::currentDateTime().toSecsSinceEpoch();
    // 如果解析没给出系列名，就用默认名字 "series"
    addDataPoint(name.isEmpty() ? QStringLiteral("series") : name, now, value);
}

// 【窗口 B】收到"带标签的包裹"时走这里（MQTT）
// 【资料 3.7.2】map 里带 topic + payload，按 Topic 分系列
void ChartModule::feedData(const QVariantMap &map)
{
    // 包裹里必须有 payload（真正的数据内容），否则不处理
    if (!map.contains(QStringLiteral("payload"))) return;
    // 取出真正的数据内容（比如 "23.5"）
    const QByteArray payload = map.value(QStringLiteral("payload")).toByteArray();
    // 取出 Topic（比如 "sensors/temp"），用它当系列名 → 不同 Topic 就是不同曲线
    QString name = map.value(QStringLiteral("topic")).toString();

    const double value = parseValue(payload, &name);
    if (std::isnan(value)) return;

    // 时间戳优先用 MQTT 消息里带的（更准确）；没有就用当前时间兜底
    double time = map.value(QStringLiteral("time")).toDouble();
    if (time <= 0) time = QDateTime::currentDateTime().toSecsSinceEpoch();

    addDataPoint(name.isEmpty() ? QStringLiteral("series") : name, time, value);
}

void ChartModule::clearData()
{
    if (m_tracer) m_tracer->setGraph(nullptr);
    if (m_tracer) m_tracer->setVisible(false);
    if (m_tracerLabel) m_tracerLabel->setVisible(false);

    m_plot->clearGraphs();   // 会自动删除所有 QCPGraph
    m_series.clear();
    m_data.clear();
    updateAxes();
    emit seriesChanged();
    m_plot->replot(QCustomPlot::rpQueuedReplot);
}

// ============================================================================
// 【资料 3.6.5】鼠标追踪：找到离鼠标最近的点，显示 tracer 和浮动标签
// ============================================================================
void ChartModule::onMouseMove(QMouseEvent *event)
{
    // 【小白课堂：两套坐标，必须换算】
    //   鼠标给的是"屏幕像素坐标"（比如第 300 行第 500 列），
    //   但数据点存的是"时间-数值坐标"（比如 1700000000 秒, 23.5）。
    //   两者完全不是一个世界的东西，要用 pixelToCoord() 把像素翻译成数据坐标，
    //   才能比较"鼠标离哪个数据点最近"。
    const QPointF pos(m_plot->xAxis->pixelToCoord(event->pos().x()),
                      m_plot->yAxis->pixelToCoord(event->pos().y()));

    QCPGraph *bestGraph = nullptr;
    double bestKey = 0, bestValue = 0;
    double bestDist = std::numeric_limits<double>::max();

    for (auto it = m_series.constBegin(); it != m_series.constEnd(); ++it) {
        QCPGraph *graph = it.value();
        if (!graph) continue;
        auto data = graph->data();
        for (auto d = data->constBegin(); d != data->constEnd(); ++d) {
            const double dist = qAbs(d->key - pos.x());
            if (dist < bestDist) {
                bestDist = dist;
                bestKey = d->key;
                bestValue = d->value;
                bestGraph = graph;
            }
        }
    }

    if (!bestGraph || bestDist > 1e9) {
        m_tracer->setVisible(false);
        m_tracerLabel->setVisible(false);
        return;
    }

    m_tracer->setGraph(bestGraph);
    m_tracer->setGraphKey(bestKey);
    m_tracer->updatePosition();
    m_tracer->setVisible(true);

    const QString when = QDateTime::fromSecsSinceEpoch(static_cast<qint64>(bestKey))
                             .toString(QStringLiteral("hh:mm:ss"));
    m_tracerLabel->setText(QStringLiteral("%1  %2: %3")
                               .arg(when, bestGraph->name())
                               .arg(bestValue, 0, 'f', 2));
    m_tracerLabel->position->setCoords(bestKey, bestValue);
    m_tracerLabel->setVisible(true);

    m_plot->replot(QCustomPlot::rpQueuedReplot);
}

// ============================================================================
// 主题 / 导出 / 属性 setter
// ============================================================================
// 【小白课堂：主题切换就是"换颜色"】
//   night 为 true（夜间）就用深色背景+浅色字，false（日间）就反过来。
//   每一处颜色都单独设置，是因为 QCustomPlot 不像 CSS 那样能一键换肤。
void ChartModule::applyTheme(bool night)
{
    const QColor bg(night ? "#1a1a2e" : "#ffffff");       // 画布背景色
    const QColor label(night ? "#aaaaaa" : "#555555");    // 坐标轴文字/线条颜色
    const QColor grid(night ? "#333344" : "#e5e5e5");     // 网格线颜色

    m_plot->setBackground(QBrush(bg));
    m_plot->xAxis->setLabelColor(label);
    m_plot->yAxis->setLabelColor(label);
    m_plot->xAxis->setTickLabelColor(label);
    m_plot->yAxis->setTickLabelColor(label);
    m_plot->xAxis->setBasePen(QPen(label));
    m_plot->yAxis->setBasePen(QPen(label));
    m_plot->xAxis->setTickPen(QPen(label));
    m_plot->yAxis->setTickPen(QPen(label));
    m_plot->xAxis->grid()->setPen(QPen(grid));
    m_plot->yAxis->grid()->setPen(QPen(grid));
    m_plot->legend->setTextColor(label);
    m_plot->replot(QCustomPlot::rpQueuedReplot);
}

// 【修复】PNG 导出
// 旧代码有两个坑：
//   1) QML 传死路径 "chart.png"，是相对路径，文件存到进程工作目录，用户找不到；
//   2) savePng(path, -1, -1, false, -1) 第 4 个参数是 double scale（缩放倍数），
//      这里传 false 即 0，qcustomplot 会生成 0×0 的空图，savePng 返回 false，导出失败。
// 现在：弹“另存为”对话框让用户选路径；scale 用默认 1.0（不缩放，按控件像素尺寸导出）。
void ChartModule::exportToPng()
{
    // getSaveFileName 返回用户选中的完整路径；点“取消”返回空串，此时不导出
    const QString path = QFileDialog::getSaveFileName(
        this,
        tr("导出 PNG"),
        QDir::homePath() + QStringLiteral("/chart.png"),   // 默认文件名，落在用户主目录
        tr("PNG 图片 (*.png)"));
    if (path.isEmpty())
        return;

    // width/height 传 -1 → qcustomplot 用控件当前像素尺寸；scale 不传 → 默认 1.0
    const bool ok = m_plot->savePng(path);
    QMessageBox::information(this, tr("导出 PNG"),
        ok ? tr("已保存：\n%1").arg(path) : tr("保存失败，请检查目录是否可写。"));
}

// 【修复】PDF 导出，思路和 PNG 一样：弹对话框选路径。
// 注意 savePdf 第 4 个参数是 QCP::ExportPen（不是 bool），保留 epAllowCosmetic。
void ChartModule::exportToPdf()
{
    const QString path = QFileDialog::getSaveFileName(
        this,
        tr("导出 PDF"),
        QDir::homePath() + QStringLiteral("/chart.pdf"),
        tr("PDF 文档 (*.pdf)"));
    if (path.isEmpty())
        return;

    const bool ok = m_plot->savePdf(path, -1, -1, QCP::epAllowCosmetic);
    QMessageBox::information(this, tr("导出 PDF"),
        ok ? tr("已保存：\n%1").arg(path) : tr("保存失败，请检查目录是否可写。"));
}

// ----------------------------------------------------------------------------
// 【小白课堂：下面这些 setter 为什么要先判断"值没变就返回"？】
//   因为 QML 和 C++ 是双向同步的：
//     QML 输入框改了 → 调 setFormat() → 发 formatChanged() → QML 又刷新输入框...
//   如果不判断，就会形成"你通知我、我又通知你"的无限循环（回环）。
//   加一句 if (旧值 == 新值) return; 就能在值没真变时切断循环。
//   这是 Qt 双向绑定里非常经典的写法，务必记住。
// ----------------------------------------------------------------------------
void ChartModule::setFormat(int format)
{
    if (m_format == format) return;                 // 值没变，不做事（防回环）
    m_format = qBound(0, format, 6);                // 限制在 0~6 范围内，防止越界
    emit formatChanged();                           // 通知 QML："我变了，你刷新一下"
}

void ChartModule::setJsonKeyPath(const QString &path)
{
    if (m_jsonKeyPath != path) { m_jsonKeyPath = path; emit jsonKeyPathChanged(); }
}

void ChartModule::setDelimiter(const QString &delimiter)
{
    if (m_delimiter != delimiter) { m_delimiter = delimiter; emit delimiterChanged(); }
}

void ChartModule::setColumn(int column)
{
    if (m_column != column) { m_column = column; emit columnChanged(); }
}

void ChartModule::setPattern(const QString &pattern)
{
    if (m_pattern != pattern) { m_pattern = pattern; emit patternChanged(); }
}

void ChartModule::setMaxPoints(int count)
{
    if (m_maxPoints == count) return;
    m_maxPoints = qMax(10, count);
    for (auto it = m_data.begin(); it != m_data.end(); ++it) {
        while (it.value().size() > m_maxPoints) it.value().removeFirst();
        if (auto *graph = m_series.value(it.key(), nullptr)) {
            QVector<double> keys, values;
            for (const auto &pt : it.value()) {
                keys.append(pt.x());
                values.append(pt.y());
            }
            graph->setData(keys, values, true);
        }
    }
    emit maxPointsChanged();
    m_plot->replot(QCustomPlot::rpQueuedReplot);
}
