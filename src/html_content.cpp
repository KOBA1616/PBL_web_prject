#include "html_content.h"

// デバッグ用：必要最小限のジョイスティック機能のみ
// 段階的にコメントアウトを外してテストする

const char index_html[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html>
<head>
    <title>Pico W - Minimal Debug</title>
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <style>
        body {
            font-family: Arial, sans-serif;
            display: flex;
            flex-direction: column;
            align-items: center;
            background-color: #f0f0f0;
            padding: 20px;
        }
        
        #status {
            font-size: 18px;
            font-weight: bold;
            margin: 20px;
            padding: 10px;
            background: #fff;
            border-radius: 4px;
            text-align: center;
            min-width: 300px;
        }
        
        .control-panel {
            background: #fff;
            padding: 20px;
            border-radius: 8px;
            margin: 10px;
            box-shadow: 0 2px 4px rgba(0,0,0,0.1);
        }
        
        button {
            background: #007bff;
            color: white;
            border: none;
            padding: 12px 24px;
            border-radius: 4px;
            cursor: pointer;
            margin: 5px;
            font-size: 16px;
        }
        
        button:hover { background: #0056b3; }
        button:disabled { background: #ccc; cursor: not-allowed; }
        
        #joystick-base {
            width: 200px;
            height: 200px;
            background: #ddd;
            border-radius: 50%;
            position: relative;
            margin: 20px auto;
            border: 3px solid #999;
            cursor: pointer;
        }
        
        #joystick-handle {
            width: 50px;
            height: 50px;
            background: #333;
            border-radius: 50%;
            position: absolute;
            top: 50%;
            left: 50%;
            transform: translate(-50%, -50%);
            cursor: grab;
        }
        
        .coords-display {
            font-family: monospace;
            background: #f8f9fa;
            padding: 10px;
            border-radius: 4px;
            margin: 10px 0;
        }
        
        #debug-log {
            background: #1a1a1a;
            color: #00ff00;
            padding: 10px;
            border-radius: 4px;
            height: 150px;
            overflow-y: auto;
            font-family: monospace;
            font-size: 12px;
            white-space: pre-wrap;
        }
    </style>
</head>
<body>
    <h1>🔧 Pico W - 最小限デバッグ</h1>
    
    <div id="status">ジョイスティック初期化中...</div>
    
    <!-- 基本コントロール -->
    <div class="control-panel">
        <h3>基本制御</h3>
        <button id="ping-btn">サーバー接続テスト</button>
        <button id="start-btn">START (較正)</button>
        <button id="stop-btn">STOP</button>
    </div>
    
    <!-- ジョイスティック -->
    <div class="control-panel">
        <h3>ジョイスティック (クリックでテスト)</h3>
        <div id="joystick-base">
            <div id="joystick-handle"></div>
        </div>
        <div class="coords-display">
            <div>生座標: <span id="raw-coords">(0, 0)</span></div>
            <div>正規化: <span id="norm-coords">(0.00, 0.00)</span></div>
            <div>送信状態: <span id="send-status">待機中</span></div>
        </div>
    </div>
    
    <!-- デバッグログ -->
    <div class="control-panel">
        <h3>デバッグログ</h3>
        <div id="debug-log">ジョイスティックシステム起動中...\n</div>
        <button onclick="clearLog()">クリア</button>
    </div>

    <script>
        // === グローバル変数 ===
        let joystickCenterX = 0, joystickCenterY = 0;
        let maxDisplacement = 0;
        let serverConnected = false;
        let motorsCalibrated = false;
        
        // DOM要素
        const statusEl = document.getElementById('status');
        const logEl = document.getElementById('debug-log');
        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');
        const rawCoordsEl = document.getElementById('raw-coords');
        const normCoordsEl = document.getElementById('norm-coords');
        const sendStatusEl = document.getElementById('send-status');
        
        // === ユーティリティ関数 ===
        function log(message, type = 'info') {
            const timestamp = new Date().toLocaleTimeString();
            const prefix = type === 'error' ? '❌' : type === 'success' ? '✅' : 'ℹ️';
            logEl.textContent += `[${timestamp}] ${prefix} ${message}\n`;
            logEl.scrollTop = logEl.scrollHeight;
        }
        
        function clearLog() {
            logEl.textContent = 'ログクリア\n';
        }
        
        function updateStatus(message, type = 'info') {
            statusEl.textContent = message;
            statusEl.style.backgroundColor = 
                type === 'error' ? '#ffebee' : 
                type === 'success' ? '#e8f5e8' : '#fff';
        }
          // === ステップ1: ジョイスティック座標計算 ===
        function initJoystickGeometry() {
            try {
                // 複数の方法でサイズを取得して確実性を高める
                const rect = joystickBase.getBoundingClientRect();
                const offsetWidth = joystickBase.offsetWidth;
                const computedStyle = window.getComputedStyle(joystickBase);
                const cssWidth = parseInt(computedStyle.width);
                
                log(`要素サイズ確認: rect.width=${rect.width}, offsetWidth=${offsetWidth}, cssWidth=${cssWidth}`, 'info');
                
                // 最も信頼できるサイズを選択
                const baseWidth = Math.max(rect.width, offsetWidth, cssWidth, 200); // 最小200px
                
                if (baseWidth > 0) {
                    joystickCenterX = rect.left + baseWidth / 2;
                    joystickCenterY = rect.top + baseWidth / 2;
                    maxDisplacement = Math.max((baseWidth / 2 - 25), 50); // 25 = handle半径
                    
                    log(`ジョイスティック初期化成功: 中心(${joystickCenterX.toFixed(1)}, ${joystickCenterY.toFixed(1)}) 半径=${maxDisplacement.toFixed(1)}`, 'success');
                    return true;
                } else {
                    // フォールバック値を使用
                    joystickCenterX = 200; // ページ中央付近
                    joystickCenterY = 300;
                    maxDisplacement = 100;
                    log(`フォールバック値使用: 中心(${joystickCenterX}, ${joystickCenterY}) 半径=${maxDisplacement}`, 'warn');
                    return true; // フォールバック成功として扱う
                }
            } catch (error) {
                log(`初期化エラー: ${error.message}`, 'error');
                // エラー時もフォールバック値で動作可能にする
                joystickCenterX = 200;
                joystickCenterY = 300;
                maxDisplacement = 100;
                log(`エラー時フォールバック値使用`, 'warn');
                return true;
            }
        }
        
        function calculatePosition(clientX, clientY) {
            if (maxDisplacement <= 0) {
                log('座標系未初期化', 'error');
                return null;
            }
            
            // 相対座標
            const rawX = clientX - joystickCenterX;
            const rawY = clientY - joystickCenterY;
            
            // 円形制限
            const angle = Math.atan2(rawY, rawX);
            const distance = Math.min(Math.sqrt(rawX * rawX + rawY * rawY), maxDisplacement);
            
            const finalX = distance * Math.cos(angle);
            const finalY = distance * Math.sin(angle);
            
            // 正規化 (-1.0 to 1.0)
            const normalizedX = finalX / maxDisplacement;
            const normalizedY = finalY / maxDisplacement;
            
            return {
                x: Math.round(finalX * 10) / 10,
                y: Math.round(finalY * 10) / 10,
                normalizedX: Math.round(normalizedX * 1000) / 1000,
                normalizedY: Math.round(normalizedY * 1000) / 1000,
                angle: Math.round((angle * 180 / Math.PI + 360) % 360),
                distance: Math.round(distance * 10) / 10
            };
        }
        
        // === ステップ2: サーバー通信 ===
        async function sendCommand(action, data = {}) {
            try {
                sendStatusEl.textContent = '送信中...';
                sendStatusEl.style.color = '#ffa500';
                
                const payload = { action, ...data };
                log(`送信: ${action} - ${JSON.stringify(data)}`);
                
                const response = await fetch('/control', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify(payload),
                    timeout: 3000
                });
                
                if (!response.ok) {
                    throw new Error(`HTTP ${response.status}`);
                }
                
                const result = await response.json();
                log(`応答: ${JSON.stringify(result)}`, 'success');
                
                sendStatusEl.textContent = '送信成功';
                sendStatusEl.style.color = '#28a745';
                
                // 応答からシステム状態を更新
                if (result.calibrated !== undefined) {
                    motorsCalibrated = result.calibrated;
                }
                
                return result;
                
            } catch (error) {
                log(`通信エラー: ${error.message}`, 'error');
                sendStatusEl.textContent = '送信失敗';
                sendStatusEl.style.color = '#dc3545';
                throw error;
            }
        }
        
        // === ステップ3: ジョイスティック制御 ===
        async function sendJoystickData(coords) {
            if (!serverConnected) {
                log('サーバー未接続 - 送信スキップ');
                return;
            }
            
            // 最小限のデータセット
            const joystickData = {
                x: coords.x,
                y: coords.y,
                max_d: maxDisplacement,
                // コメントアウト: より詳細なデータは後で追加
                // angle: coords.angle,
                // normalized_x: coords.normalizedX,
                // normalized_y: coords.normalizedY
            };
            
            try {
                const result = await sendCommand('joystick', joystickData);
                
                if (result.error) {
                    updateStatus(`ジョイスティックエラー: ${result.status}`, 'error');
                } else {
                    updateStatus('ジョイスティック送信成功', 'success');
                }
                
            } catch (error) {
                updateStatus(`送信失敗: ${error.message}`, 'error');
            }
        }
          // === イベントハンドラ ===
        joystickBase.addEventListener('click', function(event) {
            if (maxDisplacement <= 0) {
                // 自動的に初期化を試行
                if (!initJoystickGeometry()) {
                    updateStatus('ジョイスティック初期化失敗', 'error');
                    return;
                }
            }
            
            const coords = calculatePosition(event.clientX, event.clientY);
            if (coords) {
                // 視覚的更新
                joystickHandle.style.transform = `translate(${coords.x}px, ${coords.y}px)`;
                
                // 表示更新
                rawCoordsEl.textContent = `(${coords.x}, ${coords.y})`;
                normCoordsEl.textContent = `(${coords.normalizedX}, ${coords.normalizedY})`;
                
                log(`座標: (${coords.x}, ${coords.y}) 正規化: (${coords.normalizedX}, ${coords.normalizedY})`);
                
                // 常にステータスを更新（接続状態に関係なく）
                updateStatus(`ジョイスティック座標: (${coords.x}, ${coords.y})`, 'success');
                
                // サーバー送信（接続時のみ）
                if (serverConnected) {
                    sendJoystickData(coords);
                } else {
                    sendStatusEl.textContent = 'サーバー未接続 - ローカル動作中';
                    sendStatusEl.style.color = '#ff9800';
                }
            }
        });
          // ダブルクリックでセンター復帰
        joystickBase.addEventListener('dblclick', function() {
            joystickHandle.style.transform = 'translate(-50%, -50%)';
            rawCoordsEl.textContent = '(0, 0)';
            normCoordsEl.textContent = '(0.00, 0.00)';
            log('ジョイスティック中央復帰');
            updateStatus('ジョイスティック中央に復帰', 'info');
            
            if (serverConnected) {
                sendJoystickData({ x: 0, y: 0, normalizedX: 0, normalizedY: 0 });
            } else {
                sendStatusEl.textContent = 'センター位置 - サーバー未接続';
                sendStatusEl.style.color = '#6c757d';
            }
        });
        
        // === ボタンイベント ===
        document.getElementById('ping-btn').addEventListener('click', async function() {
            try {
                updateStatus('サーバー接続テスト中...', 'info');
                const result = await sendCommand('ping');
                
                serverConnected = true;
                motorsCalibrated = result.calibrated || false;
                
                updateStatus('サーバー接続成功!', 'success');
                log(`サーバー状態: calibrated=${motorsCalibrated}`, 'success');
                
            } catch (error) {
                serverConnected = false;
                updateStatus('サーバー接続失敗', 'error');
            }
        });
        
        document.getElementById('start-btn').addEventListener('click', async function() {
            try {
                updateStatus('モーター較正中...', 'info');
                const result = await sendCommand('start');
                
                motorsCalibrated = true;
                updateStatus('モーター較正完了', 'success');
                
            } catch (error) {
                updateStatus('較正失敗', 'error');
            }
        });
        
        document.getElementById('stop-btn').addEventListener('click', async function() {
            try {
                await sendCommand('stop');
                updateStatus('モーター停止', 'info');
            } catch (error) {
                updateStatus('停止失敗', 'error');
            }
        });
          // === 初期化 ===
        document.addEventListener('DOMContentLoaded', function() {
            log('最小限デバッグページ初期化', 'success');
            
            // 即座にジョイスティック初期化を試行
            if (initJoystickGeometry()) {
                updateStatus('ジョイスティック準備完了 - クリックでテスト可能', 'success');
                log('ジョイスティック初期化成功 - サーバー接続は任意', 'success');
            } else {
                // 少し待ってから再試行
                setTimeout(() => {
                    if (initJoystickGeometry()) {
                        updateStatus('ジョイスティック準備完了 - クリックでテスト可能', 'success');
                        log('ジョイスティック初期化成功（2回目の試行）', 'success');
                    } else {
                        updateStatus('ジョイスティック初期化失敗 - Pingボタンを試してください', 'error');
                        log('ジョイスティック初期化失敗 - 手動でPingボタンをクリックしてください', 'error');
                    }
                }, 200);
            }
            
            // 自動的にPing試行（バックグラウンドで）
            setTimeout(async () => {
                try {
                    log('バックグラウンドでサーバー接続を試行中...', 'info');
                    await sendCommand('ping');
                    log('バックグラウンド接続成功', 'success');
                } catch (error) {
                    log('バックグラウンド接続失敗（ジョイスティックは使用可能）', 'info');
                }
            }, 1000);
        });
          // === デバッグ情報表示 ===
        setInterval(() => {
            // 3秒ごとに状態をログ出力
            if (maxDisplacement > 0) {
                const status = `状態: ジョイスティック=✅ サーバー=${serverConnected ? '✅' : '❌'} モーター=${motorsCalibrated ? '✅' : '❌'} 半径=${maxDisplacement.toFixed(1)}`;
                log(status);
                
                // ジョイスティックが使用可能であることを強調
                if (!serverConnected) {
                    sendStatusEl.textContent = 'ローカルテスト可能 - サーバー未接続';
                    sendStatusEl.style.color = '#17a2b8';
                }
            } else {
                log('⚠️ ジョイスティック初期化が必要です');
                // 再初期化を試行
                initJoystickGeometry();
            }
        }, 3000);
    </script>
</body>
</html>
)HTML";
