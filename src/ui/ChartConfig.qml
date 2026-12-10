/**
 * @file    ChartConfig.qml
 * @brief   Chart 模块配置工具栏 — QML 实现
 *
 * module → ChartModule*（C++ 对象，由 setupQmlUi() 注入进来的外号）
 * Q_PROPERTY：format / jsonKeyPath / delimiter / column / pattern / maxPoints
 *
 * ============================================================================
 * 【小白课堂：QML 是什么？这个文件在干什么？】
 *   QML 是一种"声明式"界面语言：你只要描述"界面上有什么控件、长什么样"，
 *   不用像 C++ 那样一步步写代码去创建。它比 C++ 写界面简洁很多。
 *
 *   这个文件画的是图表上方的"配置栏"：格式下拉框、JSON 路径输入框、
 *   分隔符、列号、正则、点数、几个按钮。它长得像界面，本质是个"遥控器"：
 *     用户在界面上改 → 通过 module.xxx 写回 C++
 *     C++ 里的值变了 → 通过 onXxxChanged 信号让界面刷新
 *
 *   三种 import 分别是：QtQuick(基础控件) / Controls(按钮输入框) / Layouts(布局)
 * ============================================================================
 */
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: root   // id 是这个文件内部的"自称"，别的控件可以用 root.xxx 访问它
    implicitHeight: column.implicitHeight + 12   // 高度自动等于内容高度+边距
    color: nightMode ? "#1a1a2e" : "#f0f2f5"     // 三元运算符：夜间深色，日间浅色

    // property 是 QML 自己定义的属性。nightMode 由 C++ 在主题切换时设进来
    property bool nightMode: false

    function subC()  { return nightMode ? "#888" : "#666" }
    function acC()   { return nightMode ? "#60a5fa" : "#0078D4" }
    function textC() { return nightMode ? "#ddd" : "#1a1a2e" }

    // 【小白课堂：Component.onCompleted 是什么？】
    //   它是"界面加载完成时自动执行一次"的钩子。这里做"初始化"：
    //   把 C++ 里保存的配置值，一个个填进界面控件，让用户看到上次的设置。
    //   （不然输入框一开始都是空的，和 C++ 里的值对不上）
    Component.onCompleted: {
        formatCombo.currentIndex = module.format       // 下拉框选中对应格式
        keyField.text = module.jsonKeyPath             // JSON 路径
        delimField.text = module.delimiter             // 分隔符
        columnSpin.value = module.column               // 列号
        regexField.text = module.pattern               // 正则
        pointsSpin.value = module.maxPoints            // 点数上限
    }

    // 【小白课堂：Connections 是什么？】
    //   它是"监听 C++ 信号"的接线板。target: module 表示盯着 C++ 那个对象。
    //   下面每个 function onXxx() 对应 C++ 里的 xxxChanged() 信号：
    //   C++ 一喊"格式变了"，onFormatChanged 就执行，把界面同步成新值。
    Connections {
        target: module
        function onFormatChanged() { if (module) formatCombo.currentIndex = module.format }
        function onSeriesChanged() { if (seriesText) seriesText.text = qsTr("当前曲线: %1").arg(module ? module.seriesCount : 0) }
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Rectangle { width: 3; height: 18; color: acC(); radius: 1.5 }
            Text { text: qsTr("实时数据图表"); font.pixelSize: 15; font.bold: true; color: textC() }
            Text { id: seriesText; text: qsTr("当前曲线: 0"); font.pixelSize: 11; color: subC(); Layout.leftMargin: 8 }
            Item { Layout.fillWidth: true }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 8
            rowSpacing: 5
            columnSpacing: 6

            Text { text: qsTr("格式:"); color: subC(); font.pixelSize: 12 }
            ComboBox {
                id: formatCombo
                // model 是下拉框的选项列表。注意顺序必须和 C++ 的 enum Format 一致：
                // 0=自动识别, 1=JSON, 2=CSV, 3=空白分隔, 4=自定义, 5=Regex, 6=纯数字
                model: [qsTr("自动识别"), "JSON", "CSV", "空白分隔", qsTr("自定义"), "Regex", qsTr("纯数字")]
                font.pixelSize: 12
                Layout.preferredWidth: 110
                // 【反向同步】用户选了新项 → 立即写回 C++ 的 module.format
                // 下面每个输入框/数字框的 onXxxChanged 都是同样的套路：
                // "界面变了 → 写回 C++"，这样点保存/解析时 C++ 才有最新值。
                onCurrentIndexChanged: { if (module) module.format = currentIndex }
            }

            Text { text: qsTr("JSON 路径:"); color: subC(); font.pixelSize: 12 }
            TextField {
                id: keyField; text: "value"; font.pixelSize: 12
                Layout.fillWidth: true; selectByMouse: true
                onTextChanged: { if (module) module.jsonKeyPath = text }
            }

            Text { text: qsTr("分隔符:"); color: subC(); font.pixelSize: 12 }
            TextField {
                id: delimField; text: ","; font.pixelSize: 12
                Layout.preferredWidth: 50; selectByMouse: true
                onTextChanged: { if (module) module.delimiter = text }
            }

            Text { text: qsTr("列:"); color: subC(); font.pixelSize: 12 }
            SpinBox {
                id: columnSpin; from: 0; to: 32; value: 0; font.pixelSize: 12
                Layout.preferredWidth: 72
                onValueChanged: { if (module) module.column = value }
            }

            Text { text: qsTr("正则:"); color: subC(); font.pixelSize: 12 }
            TextField {
                id: regexField; font.pixelSize: 12
                Layout.fillWidth: true; selectByMouse: true
                placeholderText: "(-?\\d+(?:\\.\\d+)?)"
                onTextChanged: { if (module) module.pattern = text }
            }

            Text { text: qsTr("点数:"); color: subC(); font.pixelSize: 12 }
            SpinBox {
                id: pointsSpin; from: 10; to: 20000; value: 500; font.pixelSize: 12
                Layout.preferredWidth: 88
                onValueChanged: { if (module) module.maxPoints = value }
            }
        }

        RowLayout {
            Layout.fillWidth: true; spacing: 6
            Button {
                text: qsTr("清空曲线"); implicitHeight: 28; font.pixelSize: 12
                onClicked: { if (module) module.clearData() }
            }
            // 【修复】不再传死路径 "chart.png"：改为调用 C++ 侧无参函数，
            // 由 C++ 弹“另存为”对话框，用户自己决定存到哪里、什么文件名。
            Button {
                text: qsTr("导出 PNG"); implicitHeight: 28; font.pixelSize: 12
                onClicked: { if (module) module.exportToPng() }
            }
            Button {
                text: qsTr("导出 PDF"); implicitHeight: 28; font.pixelSize: 12
                onClicked: { if (module) module.exportToPdf() }
            }
            Item { Layout.fillWidth: true }
            Text {
                text: qsTr("数据来自其他页签的收发区（含 MQTT Topic 分系列）")
                color: subC(); font.pixelSize: 11
            }
        }
    }
}
