<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="ja_JP">
<context><name>MainWindow</name>
<message><source>Serial Debug Assistant</source><translation>シリアルデバッグアシスタント</translation></message>
<message><source>&amp;Settings</source><translation>設定(&amp;S)</translation></message>
<message><source>Clear All Rx</source><translation>受信を全てクリア</translation></message>
<message><source>Theme</source><translation>テーマ</translation></message>
<message><source>&amp;Day</source><translation>昼間(&amp;D)</translation></message>
<message><source>&amp;Night</source><translation>夜間(&amp;N)</translation></message>
<message><source>Language</source><translation>言語</translation></message>
<message><source>E&amp;xit</source><translation>終了(&amp;X)</translation></message>
<message><source>&amp;Help</source><translation>ヘルプ(&amp;H)</translation></message>
<message><source>&amp;About</source><translation>バージョン情報(&amp;A)</translation></message>
<message><source>About</source><translation>バージョン情報</translation></message>
<message><source>Ready</source><translation>準備完了</translation></message>
<message><source>Serial</source><translation>シリアル</translation></message>
<message><source>TCP</source><translation>TCP</translation></message>
<message><source>UDP</source><translation>UDP</translation></message>
<message><source>HTTP</source><translation>HTTP</translation></message>
<message><source>A modular serial debug tool based on Qt6/C++</source><translation>Qt6/C++ ベースモジュール式デバッグツール</translation></message>
<message><source>Support Serial / TCP / UDP / HTTP</source><translation>シリアル/TCP/UDP/HTTP 対応</translation></message>
<message><source>Multi-module engineering teaching project</source><translation>マルチモジュール工学教育プロジェクト</translation></message>
<message><source>Architecture: App → UI → Network → Core</source><translation>アーキテクチャ: App → UI → Network → Core</translation></message>
</context>
<context><name>ModuleBase</name>
<message><source>Configuration</source><translation>設定</translation></message>
<message><source>Receive Area</source><translation>受信エリア</translation></message>
<message><source>Send Area</source><translation>送信エリア</translation></message>
<message><source>Hex Display</source><translation>16進数表示</translation></message>
<message><source>Hex Send</source><translation>16進数送信</translation></message>
<message><source>Send</source><translation>送信</translation></message>
<message><source>Clear Rx</source><translation>受信クリア</translation></message>
<message><source>Clear Tx</source><translation>送信クリア</translation></message>
<message><source>Received data will be displayed here...</source><translation>受信データがここに表示されます...</translation></message>
<message><source>Enter data to send...
Check 'Hex Send' to input hex string, e.g.: 48 65 6C 6C 6F</source><translation>送信データを入力...
16進数送信の場合、例: 48 65 6C 6C 6F</translation></message>
<message><source>● Not connected</source><translation>● 未接続</translation></message>
</context>
<context><name>SerialModule</name>
<message><source>Refresh</source><translation>更新</translation></message>
<message><source>None</source><translation>なし</translation></message>
<message><source>Odd</source><translation>奇数</translation></message>
<message><source>Even</source><translation>偶数</translation></message>
<message><source>Open</source><translation>開く</translation></message>
<message><source>Close</source><translation>閉じる</translation></message>
<message><source>Connected</source><translation>● 接続済み</translation></message>
<message><source>Not connected</source><translation>● 未接続</translation></message>
<message><source>Serial open failed: %1</source><translation>シリアルオープン失敗: %1</translation></message>
<message><source>Serial %1 opened (%2bps)</source><translation>シリアル %1 開きました (%2bps)</translation></message>
<message><source>Serial disconnected</source><translation>シリアル切断</translation></message>
<message><source>Serial port list refreshed</source><translation>シリアルポート一覧を更新</translation></message>
</context>
<context><name>TcpModule</name>
<message><source>Client</source><translation>クライアント</translation></message>
<message><source>Server</source><translation>サーバー</translation></message>
<message><source>Open</source><translation>開く</translation></message>
<message><source>Close</source><translation>閉じる</translation></message>
<message><source>Connected</source><translation>● 接続済み</translation></message>
<message><source>Not connected</source><translation>● 未接続</translation></message>
<message><source>Connected to %1:%2</source><translation>%1:%2 に接続</translation></message>
<message><source>Disconnected</source><translation>切断されました</translation></message>
<message><source>Client connected: %1:%2</source><translation>クライアント接続: %1:%2</translation></message>
<message><source>Client connected</source><translation>● クライアント接続</translation></message>
<message><source>Listen IP (empty = all interfaces)</source><translation>Listen IP（空=全インターフェース）</translation></message>
<message><source>Enter target IP address</source><translation>対象IPを入力</translation></message>
<message><source>Listening on %1:%2 ...</source><translation>%1:%2 でリッスン中...</translation></message>
<message><source>all interfaces</source><translation>全インターフェース</translation></message>
<message><source>Error: please enter target IP</source><translation>エラー：対象IPを入力してください</translation></message>
<message><source>Connecting to %1:%2 ...</source><translation>%1:%2 に接続中...</translation></message>
<message><source>Operation failed: %1</source><translation>操作失敗: %1</translation></message>
<message><source>TCP disconnected</source><translation>TCP 切断</translation></message>
</context>
<context><name>UdpModule</name>
<message><source>Broadcast</source><translation>ブロードキャスト</translation></message>
<message><source>Local IP: </source><translation>ローカルIP: </translation></message>
<message><source>Open</source><translation>開く</translation></message>
<message><source>Close</source><translation>閉じる</translation></message>
<message><source>Listening</source><translation>● リッスン中</translation></message>
<message><source>Port</source><translation>ポート</translation></message>
<message><source>Not connected</source><translation>● 未接続</translation></message>
<message><source>[From %1:%2] </source><translation>[送信元 %1:%2] </translation></message>
<message><source>UDP bind failed: %1</source><translation>UDP バインド失敗: %1</translation></message>
<message><source>UDP bound to port %1</source><translation>UDP ポート %1 にバインド</translation></message>
<message><source>UDP closed</source><translation>UDP 終了</translation></message>
<message><source>Error: please enter target IP</source><translation>エラー：対象IPを入力してください</translation></message>
</context>
</TS>
