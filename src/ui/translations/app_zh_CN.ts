<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="zh_CN">
<context><name>MainWindow</name>
<message><source>Serial Debug Assistant</source><translation>串口调试助手</translation></message>
<message><source>&amp;Settings</source><translation>设置(&amp;S)</translation></message>
<message><source>Clear All Rx</source><translation>清空所有接收区</translation></message>
<message><source>Theme</source><translation>主题</translation></message>
<message><source>&amp;Day</source><translation>日间模式(&amp;D)</translation></message>
<message><source>&amp;Night</source><translation>夜间模式(&amp;N)</translation></message>
<message><source>Language</source><translation>语言</translation></message>
<message><source>E&amp;xit</source><translation>退出(&amp;X)</translation></message>
<message><source>&amp;Help</source><translation>帮助(&amp;H)</translation></message>
<message><source>&amp;About</source><translation>关于(&amp;A)</translation></message>
<message><source>About</source><translation>关于</translation></message>
<message><source>Ready</source><translation>就绪</translation></message>
<message><source>Serial</source><translation>串口</translation></message>
<message><source>TCP</source><translation>TCP</translation></message>
<message><source>UDP</source><translation>UDP</translation></message>
<message><source>HTTP</source><translation>HTTP</translation></message>
<message><source>A modular serial debug tool based on Qt6/C++</source><translation>基于 Qt6/C++ 的模块化串口调试工具</translation></message>
<message><source>Support Serial / TCP / UDP / HTTP</source><translation>支持串口 / TCP / UDP / HTTP 通信</translation></message>
<message><source>Multi-module engineering teaching project</source><translation>多模块工程教学项目</translation></message>
<message><source>Architecture: App → UI → Network → Core</source><translation>架构：App → UI → Network → Core</translation></message>
</context>
<context><name>ModuleBase</name>
<message><source>Configuration</source><translation>配置</translation></message>
<message><source>Receive Area</source><translation>接收区</translation></message>
<message><source>Send Area</source><translation>发送区</translation></message>
<message><source>Hex Display</source><translation>十六进制显示</translation></message>
<message><source>Hex Send</source><translation>十六进制发送</translation></message>
<message><source>Send</source><translation>发送</translation></message>
<message><source>Clear Rx</source><translation>清空接收区</translation></message>
<message><source>Clear Tx</source><translation>清空发送区</translation></message>
<message><source>Received data will be displayed here...</source><translation>接收到的数据将显示在这里...</translation></message>
<message><source>Enter data to send...
Check 'Hex Send' to input hex string, e.g.: 48 65 6C 6C 6F</source><translation>在此输入要发送的数据...
勾选"十六进制发送"后，输入 Hex 字符串如: 48 65 6C 6C 6F</translation></message>
<message><source>● Not connected</source><translation>● 未连接</translation></message>
</context>
<context><name>SerialModule</name>
<message><source>Refresh</source><translation>刷新</translation></message>
<message><source>None</source><translation>无</translation></message>
<message><source>Odd</source><translation>奇校验</translation></message>
<message><source>Even</source><translation>偶校验</translation></message>
<message><source>Open</source><translation>打开</translation></message>
<message><source>Close</source><translation>关闭</translation></message>
<message><source>Connected</source><translation>● 已连接</translation></message>
<message><source>Not connected</source><translation>● 未连接</translation></message>
<message><source>Serial open failed: %1</source><translation>串口打开失败: %1</translation></message>
<message><source>Serial %1 opened (%2bps)</source><translation>串口 %1 已打开 (%2bps)</translation></message>
<message><source>Serial disconnected</source><translation>串口已断开</translation></message>
<message><source>Serial port list refreshed</source><translation>已刷新串口列表</translation></message>
</context>
<context><name>TcpModule</name>
<message><source>Client</source><translation>客户端</translation></message>
<message><source>Server</source><translation>服务端</translation></message>
<message><source>Open</source><translation>打开</translation></message>
<message><source>Close</source><translation>关闭</translation></message>
<message><source>Connected</source><translation>● 已连接</translation></message>
<message><source>Not connected</source><translation>● 未连接</translation></message>
<message><source>Connected to %1:%2</source><translation>已连接到 %1:%2</translation></message>
<message><source>Disconnected</source><translation>连接断开</translation></message>
<message><source>Client connected: %1:%2</source><translation>客户端已连接: %1:%2</translation></message>
<message><source>Client connected</source><translation>● 客户端已连接</translation></message>
<message><source>Listen IP (empty = all interfaces)</source><translation>监听IP（留空=所有接口）</translation></message>
<message><source>Enter target IP address</source><translation>输入目标 IP 地址</translation></message>
<message><source>Listening on %1:%2 ...</source><translation>正在监听 %1:%2 ...</translation></message>
<message><source>all interfaces</source><translation>所有接口</translation></message>
<message><source>Error: please enter target IP</source><translation>错误：请输入目标 IP</translation></message>
<message><source>Connecting to %1:%2 ...</source><translation>正在连接 %1:%2 ...</translation></message>
<message><source>Operation failed: %1</source><translation>操作失败: %1</translation></message>
<message><source>TCP disconnected</source><translation>TCP 已断开</translation></message>
</context>
<context><name>UdpModule</name>
<message><source>Broadcast</source><translation>广播</translation></message>
<message><source>Local IP: </source><translation>本机 IP: </translation></message>
<message><source>Open</source><translation>打开</translation></message>
<message><source>Close</source><translation>关闭</translation></message>
<message><source>Listening</source><translation>● 监听中</translation></message>
<message><source>Port</source><translation>端口</translation></message>
<message><source>Not connected</source><translation>● 未连接</translation></message>
<message><source>[From %1:%2] </source><translation>[来自 %1:%2] </translation></message>
<message><source>UDP bind failed: %1</source><translation>UDP 绑定失败: %1</translation></message>
<message><source>UDP bound to port %1</source><translation>UDP 已绑定端口 %1</translation></message>
<message><source>UDP closed</source><translation>UDP 已关闭</translation></message>
<message><source>Error: please enter target IP</source><translation>错误：请输入目标 IP</translation></message>
</context>
</TS>
