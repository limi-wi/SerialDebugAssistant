/**
 * @file    HttpUI.qml
 * @brief   HTTP 客户端配置界面 — QML 实现
 *
 * 【C++ 绑定】module → HttpModule*（C++ 对象，由 setupQmlUi() 注入）
 *   module.sendRequest(methodIndex, url, headers, body)  // 点"发送"时调用
 *   module.saveConfig() / module.loadConfig()            // 保存/加载配置
 *   module.url / method / headers / body / busy / statusCode / statusText
 *   methodIndex: 0=GET 1=POST 2=PUT 3=DELETE
 *
 * ==================== 小白课堂：QML  basics ====================
 *   QML 是"声明式"语言：描述界面上有什么控件、怎么排列、长什么样。
 *   和 C++ 写界面的最大区别是"绑定"：
 *     text: module.busy ? "请求中" : "发送"
 *   这行不是赋值一次就完了，而是建立了一个"活"的绑定关系 ——
 *   只要 module.busy 变化，文字会自动更新，不用写任何刷新代码。
 *
 *   import 三件套：
 *     QtQuick 2.15          → Rectangle/Text/Item 等基础类型
 *     QtQuick.Controls 2.15 → Button/ComboBox/TextField 等控件
 *     QtQuick.Layouts 1.15  → RowLayout/ColumnLayout/GridLayout 布局
 *
 * 【这个界面的布局结构】
 *   Rectangle（根，背景色随主题变）
 *     └─ ColumnLayout（垂直排列）
 *          ├─ RowLayout（标题 + 状态灯）
 *          ├─ Rectangle（卡片：方法/URL/请求头/请求体的输入区）
 *          └─ RowLayout（发送/保存/加载三个按钮）
 */
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: root
    // implicitHeight： Preferred 高度。C++ 侧读取它来设置 QQuickWidget 高度
    implicitHeight: column.implicitHeight + 12
    color: nightMode ? "#1a1a2e" : "#f0f2f5"  // 夜间深色背景 / 日间浅灰背景

    // property 是 QML 自定义属性。nightMode 由 C++ 在主题切换时写进来
    property bool nightMode: false

    // ==================== 配色小函数 ====================
    // 每个函数根据 nightMode 返回不同颜色。
    // 把颜色集中在这几个函数里，改主题配色时只改这里，不用翻遍整个文件。
    function cardC()   { return nightMode ? "#252536" : "white" }    // 卡片背景
    function borderC() { return nightMode ? "#3a3a4a" : "#e0e0e0" }  // 边框
    function subC()    { return nightMode ? "#888"    : "#666" }     // 次要文字
    function acC()     { return nightMode ? "#60a5fa" : "#0078D4" }  // 强调色（按钮）
    function textC()   { return nightMode ? "#ddd"    : "#1a1a2e" }  // 主要文字

    // 【修复】启动时用 C++ 属性值初始化界面，保证 QML 与 C++ 的配置一致
    // Component.onCompleted 在界面加载完成时自动执行一次
    Component.onCompleted: {
        methodCombo.currentIndex = module.method
        urlField.text = module.url
        headersArea.text = module.headers
        bodyArea.text = module.body
    }

    // 【修复】C++ 侧 loadConfig()/sendRequest() 修改配置后，反向刷新输入框
    // Connections 是"监听 C++ 信号"的接线板：target 指向 C++ 对象，
    // 下面每个 onXxx 对应 C++ 的 xxxChanged() 信号，信号一发就执行函数。
    Connections {
        target: module
        function onUrlChanged() { if (module) urlField.text = module.url }
        function onMethodChanged() { if (module) methodCombo.currentIndex = module.method }
        function onHeadersChanged() { if (module) headersArea.text = module.headers }
        function onBodyChanged() { if (module) bodyArea.text = module.body }
    }

    // ==================== 主体：垂直布局 ====================
    ColumnLayout {
        id: column
        anchors.fill: parent          // 填满父元素
        anchors.margins: 6            // 四周留 6 像素边距
        spacing: 8                    // 各块之间间距 8 像素

        // ---------- 1. 标题栏 ----------
        RowLayout {
            Layout.fillWidth: true
            Rectangle { width: 3; height: 18; color: acC(); radius: 1.5 } // 左侧装饰条
            Text {
                text: qsTr("HTTP 客户端")
                font.pixelSize: 15; font.bold: true; color: textC()
            }
            Item { Layout.fillWidth: true }  // 弹簧：把后面的状态灯挤到最右边

            // 【修复】读取 module.busy（C++ 已提供同名属性并转发后端状态），
            // 点击发送后状态灯变黄、文字切换为"● 请求中"
            // 这就是用户之前反馈"点了发送没反应"的修复落点：
            // C++ 暴露了 busy 属性 + busyChanged 信号，这里绑定后自动刷新。
            Rectangle {
                width: 10; height: 10; radius: 5  // radius=宽度一半 → 圆形
                color: module && module.busy ? "#f59e0b" : "#22c55e"  // 黄=忙 绿=闲
            }
            Text {
                // 嵌套三元表达式：忙→"请求中"；否则有状态码→显示状态码；否则→"就绪"
                text: module && module.busy ? qsTr("● 请求中")
                      : (module && module.statusCode > 0
                         ? qsTr("● %1").arg(module.statusCode)
                         : qsTr("● 就绪"))
                font.pixelSize: 11; font.bold: true; color: subC()
            }
        }

        // ---------- 2. 配置卡片 ----------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: grid.implicitHeight + 16  // 高度由内部网格撑开
            color: cardC(); radius: 6; border.color: borderC()  // 圆角白卡片

            GridLayout {
                id: grid
                anchors.left: parent.left; anchors.right: parent.right
                anchors.top: parent.top; anchors.margins: 8
                columns: 2; rowSpacing: 6; columnSpacing: 8  // 两列：标签 + 输入框

                // 方法选择
                Text { text: qsTr("方法:"); color: subC(); font.pixelSize: 12 }
                ComboBox {
                    id: methodCombo
                    model: ["GET", "POST", "PUT", "DELETE"]  // 下拉选项
                    Layout.fillWidth: true; font.pixelSize: 12
                    // 【修复】用户切换方法时同步回 C++，保存配置才能拿到最新值
                    onCurrentIndexChanged: { if (module) module.method = currentIndex }
                }

                // URL 输入
                Text { text: qsTr("URL:"); color: subC(); font.pixelSize: 12 }
                TextField {
                    id: urlField
                    Layout.fillWidth: true
                    text: "https://httpbin.org/get"  // 默认测试地址（公开 HTTP 测试服务）
                    font.pixelSize: 12
                    placeholderText: "https://example.com/api"  // 灰色提示文字
                    selectByMouse: true  // 允许鼠标选中文字（QML 默认不能选！）
                    // 【修复】编辑 URL 时同步回 C++ 属性
                    onTextChanged: { if (module) module.url = text }
                }

                // 请求头输入（多行）
                Text {
                    text: qsTr("请求头:"); color: subC(); font.pixelSize: 12
                    Layout.alignment: Qt.AlignTop  // 标签顶部对齐，和上面的多行框对齐
                }
                TextArea {
                    id: headersArea
                    Layout.fillWidth: true
                    Layout.preferredHeight: 56
                    font.pixelSize: 11
                    // 提示用户每行写一个 "键: 值"
                    placeholderText: "Accept: application/json\nAuthorization: Bearer ..."
                    wrapMode: TextArea.Wrap  // 长行自动换行
                    selectByMouse: true
                    // 【修复】编辑请求头时同步回 C++ 属性
                    onTextChanged: { if (module) module.headers = text }
                }

                // 请求体输入（多行）
                Text {
                    text: qsTr("请求体:"); color: subC(); font.pixelSize: 12
                    Layout.alignment: Qt.AlignTop
                }
                TextArea {
                    id: bodyArea
                    Layout.fillWidth: true
                    Layout.preferredHeight: 56
                    font.pixelSize: 11
                    placeholderText: qsTr("POST/PUT 的请求内容（GET/DELETE 可留空）")
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                    // 【修复】编辑请求体时同步回 C++ 属性
                    onTextChanged: { if (module) module.body = text }
                }
            }
        }

        // ---------- 3. 按钮栏 ----------
        RowLayout {
            Layout.fillWidth: true; spacing: 6

            // 【修复】按钮文字/启用状态改读 module.busy；
            // 后端 isBusyChanged → HttpModule::busyChanged 后即可切到"请求中..."
            // 用户点按钮时直接把界面上的四个值传给 C++，不让 C++ 自己去读界面控件
            Button {
                id: sendBtn
                text: module && module.busy ? qsTr("请求中...") : qsTr("发送请求")
                implicitHeight: 32
                font.pixelSize: 12; font.bold: true
                enabled: module !== null && !(module.busy)  // 请求中禁用，防止重复点击
                onClicked: {
                    if (!module) return
                    module.sendRequest(methodCombo.currentIndex, urlField.text,
                                       headersArea.text, bodyArea.text)
                }
                // 自定义按钮外观：覆盖 contentItem 和 background
                contentItem: Text {
                    text: sendBtn.text; color: "white"; font: sendBtn.font
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 4
                    color: sendBtn.enabled ? acC() : "#c0c0c0"  // 禁用时灰色
                }
            }

            // 【修复】C++ 已补 Q_INVOKABLE saveConfig()/loadConfig()，这两个按钮才真正有效
            // 以前调用的是不存在的方法，点了没反应也不报错（QML 的坑）
            Button {
                text: qsTr("保存配置"); implicitHeight: 32; font.pixelSize: 12
                onClicked: { if (module) module.saveConfig() }
            }
            Button {
                text: qsTr("加载配置"); implicitHeight: 32; font.pixelSize: 12
                onClicked: { if (module) module.loadConfig() }
            }
            Item { Layout.fillWidth: true }  // 弹簧，把按钮挤到左边
        }
    }
}
