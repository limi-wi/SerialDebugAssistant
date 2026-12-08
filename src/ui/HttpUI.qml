/**
 * @file    HttpUI.qml
 * @brief   HTTP 客户端配置界面 — QML 实现
 *
 * 【C++ 绑定】module → HttpModule*
 *   module.sendRequest(methodIndex, url, headers, body)
 *   module.url / method / headers / body / busy / statusCode / statusText
 *   methodIndex: 0=GET 1=POST 2=PUT 3=DELETE
 */
import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

Rectangle {
    id: root
    implicitHeight: column.implicitHeight + 12
    color: nightMode ? "#1a1a2e" : "#f0f2f5"

    property bool nightMode: false

    function cardC()   { return nightMode ? "#252536" : "white" }
    function borderC() { return nightMode ? "#3a3a4a" : "#e0e0e0" }
    function subC()    { return nightMode ? "#888"    : "#666" }
    function acC()     { return nightMode ? "#60a5fa" : "#0078D4" }
    function textC()   { return nightMode ? "#ddd"    : "#1a1a2e" }

    // 【修复】启动时用 C++ 属性值初始化界面，保证 QML 与 C++ 的配置一致
    Component.onCompleted: {
        methodCombo.currentIndex = module.method
        urlField.text = module.url
        headersArea.text = module.headers
        bodyArea.text = module.body
    }

    // 【修复】C++ 侧 loadConfig()/sendRequest() 修改配置后，反向刷新输入框
    Connections {
        target: module
        function onUrlChanged() { if (module) urlField.text = module.url }
        function onMethodChanged() { if (module) methodCombo.currentIndex = module.method }
        function onHeadersChanged() { if (module) headersArea.text = module.headers }
        function onBodyChanged() { if (module) bodyArea.text = module.body }
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: 6
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Rectangle { width: 3; height: 18; color: acC(); radius: 1.5 }
            Text {
                text: qsTr("HTTP 客户端")
                font.pixelSize: 15; font.bold: true; color: textC()
            }
            Item { Layout.fillWidth: true }
            // 【修复】读取 module.busy（C++ 已提供同名属性并转发后端状态），
            // 点击发送后状态灯变黄、文字切换为“● 请求中”
            Rectangle {
                width: 10; height: 10; radius: 5
                color: module && module.busy ? "#f59e0b" : "#22c55e"
            }
            Text {
                text: module && module.busy ? qsTr("● 请求中")
                      : (module && module.statusCode > 0
                         ? qsTr("● %1").arg(module.statusCode)
                         : qsTr("● 就绪"))
                font.pixelSize: 11; font.bold: true; color: subC()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: grid.implicitHeight + 16
            color: cardC(); radius: 6; border.color: borderC()

            GridLayout {
                id: grid
                anchors.left: parent.left; anchors.right: parent.right
                anchors.top: parent.top; anchors.margins: 8
                columns: 2; rowSpacing: 6; columnSpacing: 8

                Text { text: qsTr("方法:"); color: subC(); font.pixelSize: 12 }
                ComboBox {
                    id: methodCombo
                    model: ["GET", "POST", "PUT", "DELETE"]
                    Layout.fillWidth: true; font.pixelSize: 12
                    // 【修复】用户切换方法时同步回 C++，保存配置才能拿到最新值
                    onCurrentIndexChanged: { if (module) module.method = currentIndex }
                }


                Text { text: qsTr("URL:"); color: subC(); font.pixelSize: 12 }
                TextField {
                    id: urlField
                    Layout.fillWidth: true
                    text: "https://httpbin.org/get"
                    font.pixelSize: 12
                    placeholderText: "https://example.com/api"
                    selectByMouse: true
                    // 【修复】编辑 URL 时同步回 C++ 属性
                    onTextChanged: { if (module) module.url = text }
                }

                Text {
                    text: qsTr("请求头:"); color: subC(); font.pixelSize: 12
                    Layout.alignment: Qt.AlignTop
                }
                TextArea {
                    id: headersArea
                    Layout.fillWidth: true
                    Layout.preferredHeight: 56
                    font.pixelSize: 11
                    placeholderText: "Accept: application/json\nAuthorization: Bearer ..."
                    wrapMode: TextArea.Wrap
                    selectByMouse: true
                    // 【修复】编辑请求头时同步回 C++ 属性
                    onTextChanged: { if (module) module.headers = text }
                }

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

        RowLayout {
            Layout.fillWidth: true; spacing: 6

            // 【修复】按钮文字/启用状态改读 module.busy；
            // 后端 isBusyChanged → HttpModule::busyChanged 后即可切到“请求中...”
            Button {
                id: sendBtn
                text: module && module.busy ? qsTr("请求中...") : qsTr("发送请求")
                implicitHeight: 32
                font.pixelSize: 12; font.bold: true
                enabled: module !== null && !(module.busy)
                onClicked: {
                    if (!module) return
                    module.sendRequest(methodCombo.currentIndex, urlField.text,
                                       headersArea.text, bodyArea.text)
                }
                contentItem: Text {
                    text: sendBtn.text; color: "white"; font: sendBtn.font
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                background: Rectangle {
                    radius: 4
                    color: sendBtn.enabled ? acC() : "#c0c0c0"
                }
            }

            // 【修复】C++ 已补 Q_INVOKABLE saveConfig()/loadConfig()，这两个按钮才真正有效
            Button {
                text: qsTr("保存配置"); implicitHeight: 32; font.pixelSize: 12
                onClicked: { if (module) module.saveConfig() }
            }
            Button {
                text: qsTr("加载配置"); implicitHeight: 32; font.pixelSize: 12
                onClicked: { if (module) module.loadConfig() }
            }
            Item { Layout.fillWidth: true }
        }
    }
}
