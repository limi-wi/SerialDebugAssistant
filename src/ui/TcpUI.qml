/**
 * @file    TcpUI.qml
 * @brief   TCP 模块配置界面 — QML 实现（服务端 / 客户端双模式）
 *
 * 【C++ 绑定】
 *   root.backend → TcpBackend*
 *   root.module  → TcpModule*
 *
 * 【接口约定】如与你的 C++ 实现不同，只需改下面几处调用：
 *   module.openWithParams(localPort, targetIp, targetPort, mode)
 *       mode: 0 = TCP服务端, 1 = TCP客户端
 *   module.close()
 *   module.saveConfig(localPort, targetIp, targetPort, mode)
 *   module.loadConfig()
 *   module.localAddresses()  → QStringList（单个字符串也兼容）
 *   backend.isBound（建议带 NOTIFY）+ statusChanged(bool) 信号
 *
 * ==================== 小白课堂：这个文件为什么反复强调 module/backend？ ====================
 *   QML 里访问 C++ 对象有两条路：
 *     1. C++ 用 setContextProperty("module", 对象) 注册成"全局变量"
 *     2. C++ 用 root->setProperty("module", 对象) 直接写进根对象属性
 *
 *   本文件第 28~29 行自己声明了 property QtObject backend / module，
 *   这会"遮蔽"第 1 条路的全局变量 —— 也就是说 QML 里的 module 永远是 null，
 *   点绑定按钮没有任何反应，而且不报错！这就是之前"TCP 不能绑定"的真正原因。
 *
 *   修复方法：C++ 侧（tcpmodule.cpp 的 setupQmlUi）改用第 2 条路，
 *   直接给根对象属性赋值。所以本文件里的 module/backend 最终都有真实对象。
 *
 * 【模式切换】
 *   标题栏的 modeCombo 决定当前是"服务端"还是"客户端"：
 *     服务端：只需要填本地端口，目标 IP/端口输入框会变灰
 *     客户端：需要填目标 IP + 端口，连接对方
 *   模式变化时只是 UI 变化，不会自动断开已有连接。
 */

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: root
    implicitHeight: column.implicitHeight + 12
    color: nightMode ? "#1a1a2e" : "#f0f2f5"

    property QtObject backend: null
    property QtObject module: null
    property bool nightMode: false
    property bool isBound: backend ? backend.isBound : false

    // 模式下标：0 = 服务端，1 = 客户端
    readonly property int serverMode: 0
    readonly property int clientMode: 1

    function cardC()   { return nightMode ? "#252536" : "white" }
    function borderC() { return nightMode ? "#3a3a4a" : "#e0e0e0" }
    function subC()    { return nightMode ? "#888"    : "#666" }
    function acC()     { return nightMode ? "#60a5fa" : "#0078D4" }

    // 监听后端状态变化。
    // 【为什么需要这个 Connections？】
    //   C++ 的 backend 没有把 isBound 声明成 Q_PROPERTY（就没有 NOTIFY 信号），
    //   所以 QML 无法自动感知状态变化。只能靠 backend 主动发 statusChanged(bool)，
    //   这里收到信号后手动更新 root.isBound，状态灯和按钮文字才会跟着变。
    // 若 backend.isBound 带 NOTIFY，可删掉本段，仅靠上面的属性绑定即可。
    Connections {
        target: root.backend
        function onStatusChanged(bound) { root.isBound = bound }
    }

    // C++ 可能在 QML 创建完成后才设置 module，
    // 所以不能只写 Component.onCompleted，用 onModuleChanged 更可靠。
    // 【onModuleChanged 是什么？】
    //   QML 里任何属性都有自动生成的 on属性名Changed 信号处理器。
    //   module 一开始是 null，C++ 后面 setProperty 塞进来时会触发这个处理器，
    //   此时才去调用 module.localAddresses() 拿本机 IP 列表，避免空指针。
    // 【为什么要兼容 string 和数组两种返回值？】
    //   TcpModule::localAddresses() 返回 QStringList（QML 里是数组），
    //   但有些旧版本返回逗号拼接的字符串。这里两种都兼容，健壮性好。
    onModuleChanged: {
        if (!module) return
        var ips = module.localAddresses()
        var list = []
        if (typeof ips === "string") {
            if (ips.length > 0) list.push(ips)
        } else if (ips && ips.length) {
            for (var i = 0; i < ips.length; ++i) list.push(ips[i])
        }
        localAddrText.text = list.length > 0 ? list.join(", ") : qsTr("—")
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 6
        spacing: 8

        // ── 标题行 ──
        RowLayout {
            Layout.fillWidth: true
            Rectangle { width: 3; height: 18; color: acC(); radius: 1.5 }
            Text {
                text: qsTr("TCP 配置"); font.pixelSize: 15; font.bold: true
                color: nightMode ? "#ddd" : "#1a1a2e"
            }
            Item { Layout.fillWidth: true }

            Rectangle {
                width: 10; height: 10; radius: 5
                color: isBound ? "#22c55e" : "#999"
            }

            ComboBox {
                id: modeCombo
                Layout.preferredWidth: 110
                model: [qsTr("TCP服务端"), qsTr("TCP客户端")]
                font.pixelSize: 12
                // 模式变化只驱动 UI，不再只打印日志
            }

            Text {
                text: isBound ? qsTr("● 已绑定") : qsTr("● 未绑定")
                font.pixelSize: 11; font.bold: true
                color: isBound ? "#22c55e" : subC()
            }
        }

        // ── 配置卡片 ──
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: grid.implicitHeight + 16
            color: cardC(); radius: 6; border.color: borderC()

            GridLayout {
                id: grid
                anchors.left: parent.left; anchors.right: parent.right
                anchors.top: parent.top; anchors.margins: 8
                columns: 2; rowSpacing: 6; columnSpacing: 8

                // 本地端口（服务端/客户端都要用）
                Text { text: qsTr("本地端口:"); color: subC(); font.pixelSize: 12 }
                SpinBox {
                    id: localPortSpin
                    from: 1; to: 65535; value: 5000
                    editable: true
                    stepSize: 1
                    font.pixelSize: 12
                    Layout.fillWidth: true
                    validator: IntValidator { bottom: 1; top: 65535 }
                    textFromValue: function(v) { return String(v) }
                    valueFromText: function(text) {
                        var n = parseInt(text, 10)
                        return isNaN(n) ? localPortSpin.value
                                        : Math.max(1, Math.min(65535, n))
                    }
                }

                // 目标 IP（仅客户端模式可用）
                Text { text: qsTr("目标 IP:"); color: subC(); font.pixelSize: 12 }
                TextField {
                    id: targetIpField
                    text: "127.0.0.1"; font.pixelSize: 12
                    Layout.fillWidth: true; placeholderText: "127.0.0.1"
                    enabled: modeCombo.currentIndex === root.clientMode
                }

                // 目标端口（仅客户端模式可用）
                Text { text: qsTr("目标端口:"); color: subC(); font.pixelSize: 12 }
                SpinBox {
                    id: targetPortSpin
                    from: 1; to: 65535; value: 5001
                    enabled: modeCombo.currentIndex === root.clientMode
                    editable: true
                    stepSize: 1
                    font.pixelSize: 12
                    Layout.fillWidth: true
                    validator: IntValidator { bottom: 1; top: 65535 }
                    textFromValue: function(v) { return String(v) }
                    valueFromText: function(text) {
                        var n = parseInt(text, 10)
                        return isNaN(n) ? targetPortSpin.value
                                        : Math.max(1, Math.min(65535, n))
                    }
                }

                // 本机 IP 显示
                Text { text: qsTr("本机 IP:"); color: subC(); font.pixelSize: 12 }
                Text {
                    id: localAddrText
                    text: qsTr("—"); font.pixelSize: 11; color: subC()
                    Layout.fillWidth: true
                }

                // 模式提示
                Text {
                    Layout.columnSpan: 2
                    font.pixelSize: 11
                    color: modeCombo.currentIndex === root.serverMode ? subC() : acC()
                    text: modeCombo.currentIndex === root.serverMode
                          ? qsTr("服务端模式：监听本地端口，目标地址不生效")
                          : qsTr("客户端模式：连接上面的目标地址")
                }
            }
        }

        // ── 操作按钮 ──
        RowLayout {
            Layout.fillWidth: true; spacing: 6

            // 绑定 / 解绑（状态由后端信号驱动，不在 QML 里手动改 isBound）
            Button {
                id: openBtn
                text: isBound ? qsTr("解绑") : qsTr("绑定")
                implicitHeight: 32; font.pixelSize: 12; font.bold: true
                enabled: module !== null
                contentItem: Text {
                    text: openBtn.text; color: "white"; font: openBtn.font
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 4
                    color: isBound ? "#D13438"
                           : openBtn.enabled ? "#0078D4" : "#c0c0c0"
                }
                onClicked: {
                    if (!module) return
                    if (isBound) {
                        // 【BUG#1】解绑调用：这里要求 C++ 的 close() 带 Q_INVOKABLE，
                        // 否则 QML 调不到（原代码没加，所以点了没反应）。见 tcpmodule.h。
                        module.close()
                    } else {
                        // 如果你的 C++ 是 openServer() / openClient() 两个方法，
                        // 把这里替换成对应调用即可，参数不变。
                        // ✅ 新代码（适配你刚写的 C++ 接口）
                        if (modeCombo.currentIndex === root.serverMode) {
                            // 服务端模式：只需要监听本地端口
                            var ok = module.listen(localPortSpin.value)
                            if (!ok) console.log("监听失败，请检查端口是否被占用")
                        } else {
                            // 客户端模式：连接目标 IP 和端口
                            var ok = module.connectToHost(targetIpField.text, targetPortSpin.value)
                            if (!ok) console.log("连接失败，请检查 IP 和端口")
                        }
                    }
                }
            }

            // 保存配置（把模式一起存下来）
            Button {
                text: qsTr("保存配置"); implicitHeight: 32; font.pixelSize: 12
                onClicked: {
                    // if (module) module.saveConfig(...) // TODO: C++ 补全后再开
                    console.log("暂未实现保存配置功能")
                }
            }

            // 加载配置
            Button {
                text: qsTr("加载配置"); implicitHeight: 32; font.pixelSize: 12
                onClicked: {
                    // if (module) module.loadConfig() // TODO: C++ 补全后再开
                    console.log("暂未实现加载配置功能")
                }
            }

            Item { Layout.fillWidth: true }
        }
    }
}
