/**
 * @file    MqttUI.qml
 * @brief   MQTT 客户端配置界面 — QML 实现
 *
 * 【小白课堂：QML 和 C++ 是怎么连起来的？】
 *   C++ 里 new 一个 MqttModule，然后用
 *       rootContext()->setContextProperty("module", mqttModule)
 *   把这个对象取名为 module 注入 QML。
 *   之后 QML 里所有 module.xxx 都是在访问 C++ 对象：
 *
 *     module.host              → MqttModule::host()          （Q_PROPERTY）
 *     module.connected         → MqttModule::isConnected()   （Q_PROPERTY）
 *     module.connectTo(...)    → MqttModule::connectTo(...)  （Q_INVOKABLE）
 *     onHostChanged: {...}     → C++ 发出 hostChanged() 信号时执行
 *
 *   所以 C++ 侧必须提供同名属性和函数，少一个就会在输出窗口看到
 *   "Cannot read property 'xxx' of undefined"。
 *
 * root.backend 是本文件预留的扩展位（当前没用到）：
 *   如果以后想让 QML 直接读 MqttBackend 的 statusCode 等，可以再注入。
 *
 * ==================== 小白课堂：MQTT 的三个核心概念 ====================
 *
 *   1. Broker（消息代理 / 服务器）
 *      所有消息都先发给它，它再转发给订阅者。本程序默认连 127.0.0.1:1883。
 *      注意：demo002 有内置 Broker，demo 没有 —— 测试时要自己开一个（如 Mosquitto）。
 *
 *   2. Topic（主题）
 *      像"频道"一样的字符串，例如 sensors/data。发布者往这个主题发消息，
 *      订阅了这个主题的客户端就能收到。支持层级，如 home/room1/temp。
 *
 *   3. QoS（服务质量）
 *      0 = 最多一次（发完不管，最快但可能丢）
 *      1 = 至少一次（保证送到，可能重复）
 *      2 = 恰好一次（保证且只送一次，最慢）
 *
 * 【订阅框和发布框为什么共用 module.topic？】
 *   C++ 里只有一个 m_topic 属性，两个输入框都绑定到它，改一个另一个跟着变。
 *   这样设计是为了简化，但也意味着不能同时订阅 A、发布到 B —— 了解即可。
 */
// 【集成说明】本 QML 来自 MQTT 工程，内容保持原样；并入 demo 后资源路径为
// qrc:/qml/MQTTUI.qml，C++ 侧的 module 对象由 MqttModule 注册。
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: root
    implicitHeight: column.implicitHeight + 12
    color: nightMode ? "#1a1a2e" : "#f0f2f5"

    // 夜间模式开关：目前是 QML 内部属性，C++ 可通过 root->setProperty 改它
    property bool nightMode: false

    // 下面几个小函数只是“按主题选颜色”，跟业务逻辑无关，纯界面美化
    function cardC()   { return nightMode ? "#252536" : "white" }
    function borderC() { return nightMode ? "#3a3a4a" : "#e0e0e0" }
    function subC()    { return nightMode ? "#888"    : "#666" }
    function acC()     { return nightMode ? "#60a5fa" : "#0078D4" }
    function textC()   { return nightMode ? "#ddd"    : "#1a1a2e" }

    // 当前输入框里的主题是否已在后端订阅列表中（SUBACK 成功后才会为 true）
    function isSubscribed(topic) {
        return module && topic && module.topics.indexOf(topic) >= 0
    }

    // 【初始化】界面刚创建时，用 C++ 里的属性值填一遍输入框。
    // 这样做的好处：C++ 的默认值和界面永远一致，loadConfig() 之后也能复用同一套逻辑。
    Component.onCompleted: {
        hostField.text = module.host
        portSpin.value = module.port
        clientIdField.text = module.clientId
        userField.text = module.username
        passField.text = module.password
        keepAliveSpin.value = module.keepAlive
        cleanChk.checked = module.cleanSession
        subTopicField.text = module.topic
        subQosCombo.currentIndex = Math.max(0, Math.min(2, module.qos))
        pubTopicField.text = module.topic
        pubQosCombo.currentIndex = Math.max(0, Math.min(2, module.qos))
        retainChk.checked = module.retain
    }

    // 【反向刷新】C++ 属性变化时（比如点了“加载配置”），把新值写回界面。
    // 注意每个函数名字必须叫 onXxxChanged，对应 C++ 的 xxxChanged() 信号。
    //
    // 【为什么不会形成"你改我、我改你"的死循环？】
    //   用户在界面上输入 → onTextChanged → module.host = text → C++ 的 setHost()
    //   会判断"值没变就不发信号"，所以不会回头再触发 onHostChanged。
    //   C++ 的 setter 里那个简单的 if 判断，是双向绑定不打架的关键。
    Connections {
        target: module
        function onHostChanged() { if (module) hostField.text = module.host }
        function onPortChanged() { if (module) portSpin.value = module.port }
        function onClientIdChanged() { if (module) clientIdField.text = module.clientId }
        function onUsernameChanged() { if (module) userField.text = module.username }
        function onPasswordChanged() { if (module) passField.text = module.password }
        function onKeepAliveChanged() { if (module) keepAliveSpin.value = module.keepAlive }
        function onCleanSessionChanged() { if (module) cleanChk.checked = module.cleanSession }
        // 订阅框和发布框共用同一个 module.topic，所以一个信号刷两个控件
        function onTopicChanged() {
            if (!module) return
            subTopicField.text = module.topic
            pubTopicField.text = module.topic
        }
        function onQosChanged() {
            if (!module) return
            var q = Math.max(0, Math.min(2, module.qos))
            subQosCombo.currentIndex = q
            pubQosCombo.currentIndex = q
        }
        function onRetainChanged() { if (module) retainChk.checked = module.retain }
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 6
        spacing: 8

        // ---------- 标题栏 + 连接状态灯 ----------
        RowLayout {
            Layout.fillWidth: true
            Rectangle { width: 3; height: 18; color: acC(); radius: 1.5 }
            Text { text: qsTr("MQTT 客户端"); font.pixelSize: 15; font.bold: true; color: textC() }
            Item { Layout.fillWidth: true }
            // 小圆点：绿色 = 已连上 Broker，灰色 = 没连上
            Rectangle {
                width: 10; height: 10; radius: 5
                color: module && module.connected ? "#22c55e" : "#999"
            }
            Text {
                text: module && module.connected ? qsTr("● 已连接") : qsTr("● 未连接")
                font.pixelSize: 11; font.bold: true; color: subC()
            }
        }

        // ---------- 连接配置 ----------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: connGrid.implicitHeight + 16
            color: cardC(); radius: 6; border.color: borderC()
            GridLayout {
                id: connGrid
                anchors.left: parent.left; anchors.right: parent.right
                anchors.top: parent.top; anchors.margins: 8
                columns: 4; rowSpacing: 6; columnSpacing: 8

                Text { text: qsTr("Broker 地址:"); color: subC(); font.pixelSize: 12 }
                TextField {
                    id: hostField; text: "127.0.0.1"; Layout.fillWidth: true
                    font.pixelSize: 12; selectByMouse: true
                    // 【同步】用户改了输入框，立刻写回 C++ 的 module.host
                    onTextChanged: { if (module) module.host = text }
                }
                Text { text: qsTr("端口:"); color: subC(); font.pixelSize: 12 }
                SpinBox {
                    id: portSpin; from: 1; to: 65535; value: 1883; editable: true
                    font.pixelSize: 12; Layout.preferredWidth: 100
                    textFromValue: function(v) { return String(v) }
                    valueFromText: function(t) { var n=parseInt(t,10); return isNaN(n)?portSpin.value:Math.max(1,Math.min(65535,n)) }
                    onValueChanged: { if (module) module.port = value }
                }

                Text { text: qsTr("Client ID:"); color: subC(); font.pixelSize: 12 }
                TextField {
                    id: clientIdField; text: "SDA_Client"; Layout.fillWidth: true
                    font.pixelSize: 12; selectByMouse: true
                    onTextChanged: { if (module) module.clientId = text }
                }
                Text { text: qsTr("KeepAlive:"); color: subC(); font.pixelSize: 12 }
                SpinBox {
                    id: keepAliveSpin; from: 0; to: 3600; value: 60; editable: true
                    font.pixelSize: 12; Layout.preferredWidth: 100
                    onValueChanged: { if (module) module.keepAlive = value }
                }

                Text { text: qsTr("用户名:"); color: subC(); font.pixelSize: 12 }
                TextField {
                    id: userField; Layout.fillWidth: true; font.pixelSize: 12; selectByMouse: true
                    onTextChanged: { if (module) module.username = text }
                }
                Text { text: qsTr("密码:"); color: subC(); font.pixelSize: 12 }
                TextField {
                    id: passField; Layout.fillWidth: true; font.pixelSize: 12
                    echoMode: TextInput.Password; selectByMouse: true
                    onTextChanged: { if (module) module.password = text }
                }

                CheckBox {
                    id: cleanChk; text: qsTr("Clean Session"); checked: true
                    Layout.columnSpan: 4; font.pixelSize: 12
                    onToggled: { if (module) module.cleanSession = checked }
                }
            }
        }

        // ---------- 连接 / 保存 / 加载按钮 ----------
        RowLayout {
            Layout.fillWidth: true; spacing: 6
            Button {
                id: connBtn
                // 按钮文字和颜色都绑定 module.connected，C++ 状态一变界面自动变
                text: module && module.connected ? qsTr("断开") : qsTr("连接 Broker")
                implicitHeight: 30; font.pixelSize: 12; font.bold: true
                enabled: module !== null
                onClicked: {
                    if (!module) return
                    if (module.connected) {
                        // 已连接 → 断开
                        module.disconnectFromHost()
                    } else {
                        // 未连接 → 把界面上的 7 个参数一次性传给 C++
                        module.connectTo(hostField.text, portSpin.value,
                                         clientIdField.text, userField.text,
                                         passField.text, keepAliveSpin.value,
                                         cleanChk.checked)
                    }
                }
                contentItem: Text {
                    text: connBtn.text; color: "white"; font: connBtn.font
                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 4
                    color: module && module.connected ? "#D13438" : (connBtn.enabled ? acC() : "#c0c0c0")
                }
            }
            // saveConfig/loadConfig 在 C++ 用 QSettings 落盘，按钮本身只负责调用
            Button { text: qsTr("保存配置"); implicitHeight: 30; font.pixelSize: 12; onClicked: { if (module) module.saveConfig() } }
            Button { text: qsTr("加载配置"); implicitHeight: 30; font.pixelSize: 12; onClicked: { if (module) module.loadConfig() } }
            Item { Layout.fillWidth: true }
        }

        // ---------- 订阅 ----------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: subColumn.implicitHeight + 16
            color: cardC(); radius: 6; border.color: borderC()
            ColumnLayout {
                id: subColumn
                anchors.left: parent.left; anchors.right: parent.right
                anchors.top: parent.top; anchors.margins: 8
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true; spacing: 6
                    Text { text: qsTr("订阅主题:"); color: subC(); font.pixelSize: 12 }
                    TextField {
                        id: subTopicField; text: "sensors/data"; Layout.fillWidth: true
                        font.pixelSize: 12; selectByMouse: true
                        onTextChanged: { if (module) module.topic = text }
                    }
                    Text { text: qsTr("QoS:"); color: subC(); font.pixelSize: 12 }
                    ComboBox {
                        id: subQosCombo; model: [0, 1, 2]
                        Layout.preferredWidth: 64; font.pixelSize: 12
                        onCurrentIndexChanged: { if (module) module.qos = currentIndex }
                    }
                    Button {
                        id: subBtn
                        text: qsTr("订阅"); implicitHeight: 28; font.pixelSize: 12
                        enabled: module && module.connected && subTopicField.text.trim().length > 0
                        // 订阅要传两个参数：主题 + QoS
                        onClicked: { if (module) module.subscribe(subTopicField.text, subQosCombo.currentIndex) }
                        contentItem: Text {
                            text: parent.text; color: "white"; font: parent.font
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            radius: 4
                            color: isSubscribed(subTopicField.text.trim()) ? "#22c55e"
                                 : (parent.enabled ? acC() : "#c0c0c0")
                        }
                    }
                    Button {
                        id: unsubBtn
                        text: qsTr("取消订阅"); implicitHeight: 28; font.pixelSize: 12
                        enabled: module && module.connected && isSubscribed(subTopicField.text.trim())
                        onClicked: { if (module) module.unsubscribe(subTopicField.text) }
                        contentItem: Text {
                            text: parent.text; color: "white"; font: parent.font
                            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle {
                            radius: 4
                            color: parent.enabled ? "#D13438" : "#c0c0c0"
                        }
                    }
                }

                // SUBACK 回来后 module.topics 才会更新，这里给出明确反馈
                Text {
                    Layout.fillWidth: true
                    font.pixelSize: 11
                    wrapMode: Text.WrapAnywhere
                    color: isSubscribed(subTopicField.text.trim()) ? "#22c55e" : subC()
                    text: {
                        if (!module) return qsTr("未连接")
                        var t = subTopicField.text.trim()
                        if (module.lastError) return qsTr("错误: ") + module.lastError
                        if (isSubscribed(t)) return qsTr("已订阅: ") + t
                        return qsTr("未订阅: ") + (t || qsTr("(空主题)"))
                    }
                }
            }
        }

        // ---------- 发布 ----------
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: pubRow.implicitHeight + 16
            color: cardC(); radius: 6; border.color: borderC()
            RowLayout {
                id: pubRow
                anchors.left: parent.left; anchors.right: parent.right
                anchors.top: parent.top; anchors.margins: 8
                Text { text: qsTr("发布主题:"); color: subC(); font.pixelSize: 12 }
                TextField {
                    id: pubTopicField; text: "sensors/data"; Layout.fillWidth: true
                    font.pixelSize: 12; selectByMouse: true
                    onTextChanged: { if (module) module.topic = text }
                }
                Text { text: qsTr("QoS:"); color: subC(); font.pixelSize: 12 }
                ComboBox {
                    id: pubQosCombo; model: [0, 1, 2]
                    Layout.preferredWidth: 64; font.pixelSize: 12
                    onCurrentIndexChanged: { if (module) module.qos = currentIndex }
                }
                CheckBox {
                    id: retainChk; text: qsTr("Retain"); font.pixelSize: 12
                    onToggled: { if (module) module.retain = checked }
                }
                Button {
                    text: qsTr("发布"); implicitHeight: 28; font.pixelSize: 12; font.bold: true
                    // 发布要传四个参数：主题、内容、QoS、是否保留
                    onClicked: {
                        if (!module) return
                        var msg = messageField.text
                        module.publish(pubTopicField.text, msg,
                                       pubQosCombo.currentIndex, retainChk.checked)
                    }
                }
            }
        }

        // 消息输入框：内容作为 PUBLISH 报文的载荷（payload）
        TextField {
            id: messageField
            Layout.fillWidth: true
            placeholderText: qsTr("输入要发布的消息")
            font.pixelSize: 12
            selectByMouse: true
        }

        Text {
            text: qsTr("消息记录（发送 / 接收）:")
            color: subC(); font.pixelSize: 12
        }
        TextArea {
            id: messageLog
            Layout.fillWidth: true
            implicitHeight: 120
            readOnly: true
            wrapMode: TextEdit.WrapAnywhere
            font.pixelSize: 12
            text: module ? module.messages.join("\n") : ""
            // 新消息进来后自动滚到最后一行
            onTextChanged: { cursorPosition = length }
        }
    }
}
