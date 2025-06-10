#include "html_content.h"

// 超最小限のテスト版 - 基本機能のみ
const char index_html[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html>
<head>
    <title>Pico W - Basic Test</title>
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <style>
        body {
            font-family: Arial, sans-serif;
            text-align: center;
            padding: 20px;
            background-color: #f0f0f0;
        }
        
        #status {
            font-size: 18px;
            margin: 20px;
            padding: 10px;
            background: #fff;
            border-radius: 4px;
        }
        
        button {
            background: #007bff;
            color: white;
            border: none;
            padding: 12px 24px;
            border-radius: 4px;
            cursor: pointer;
            margin: 10px;
            font-size: 16px;
        }
        
        button:hover {
            background: #0056b3;
        }
        
        .info {
            background: #fff;
            padding: 15px;
            margin: 10px;
            border-radius: 8px;
            text-align: left;
        }
    </style>
</head>
<body>
    <h1>Raspberry Pi Pico W - Motor Control Test</h1>
    
    <div id="status">システム初期化中...</div>
    
    <!-- 基本制御ボタン -->
    <div>
        <button onclick="sendStartCommand()">Start Motors</button>
        <button onclick="sendStopCommand()">Stop Motors</button>
        <button onclick="testConnection()">Test Connection</button>
    </div>
    
    <!-- サーバー情報表示 -->
    <div class="info">
        <h3>接続情報:</h3>
        <p>Wi-Fi: PBL_server</p>
        <p>URL: <span id="current-url">http://192.168.42.1</span></p>
        <p>サーバー状態: <span id="server-status">確認中</span></p>
    </div>
    
    <!-- デバッグ情報 -->
    <div class="info">
        <h3>デバッグ情報:</h3>
        <div id="debug-info">待機中...</div>
        <div id="response-log"></div>
    </div>

    <script>
        let serverConnected = false;
        
        function updateStatus(message, type = 'info') {
            const statusEl = document.getElementById('status');
            statusEl.textContent = message;
            statusEl.style.backgroundColor = type === 'success' ? '#d4edda' : 
                                           type === 'error' ? '#f8d7da' : '#d1ecf1';
        }
        
        function updateDebug(message) {
            const debugEl = document.getElementById('debug-info');
            const timestamp = new Date().toLocaleTimeString();
            debugEl.innerHTML += `<br>[${timestamp}] ${message}`;
            debugEl.scrollTop = debugEl.scrollHeight;
        }
        
        function logResponse(response) {
            const logEl = document.getElementById('response-log');
            const timestamp = new Date().toLocaleTimeString();
            logEl.innerHTML += `<br><small>[${timestamp}] ${JSON.stringify(response)}</small>`;
            logEl.scrollTop = logEl.scrollHeight;
        }
        
        async function sendCommand(action, data = {}) {
            try {
                updateDebug(`Sending ${action} command...`);
                
                const payload = { action, ...data };
                const response = await fetch('/control', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify(payload)
                });
                
                const result = await response.json();
                logResponse(result);
                
                if (result.error) {
                    updateStatus(`エラー: ${result.status}`, 'error');
                    updateDebug(`Error: ${result.status}`);
                } else {
                    updateStatus(result.status, 'success');
                    updateDebug(`Success: ${result.status}`);
                }
                
                return result;
            } catch (error) {
                updateStatus(`通信エラー: ${error.message}`, 'error');
                updateDebug(`Network error: ${error.message}`);
                return { error: true, status: error.message };
            }
        }
        
        async function sendStartCommand() {
            const result = await sendCommand('start');
            if (!result.error) {
                updateStatus('モーター開始完了', 'success');
            }
        }
        
        async function sendStopCommand() {
            const result = await sendCommand('stop');
            if (!result.error) {
                updateStatus('モーター停止完了', 'success');
            }
        }
        
        async function testConnection() {
            const result = await sendCommand('ping');
            if (!result.error) {
                serverConnected = true;
                document.getElementById('server-status').textContent = '接続OK';
                updateStatus('サーバー接続確認完了', 'success');
            } else {
                serverConnected = false;
                document.getElementById('server-status').textContent = '接続エラー';
            }
        }
        
        // 初期化
        window.onload = function() {
            updateStatus('ページ読み込み完了');
            updateDebug('Basic test interface loaded');
            
            // URLを表示
            document.getElementById('current-url').textContent = window.location.href;
            
            // 接続テスト
            setTimeout(testConnection, 1000);
        };
    </script>
</body>
</html>
)HTML";
