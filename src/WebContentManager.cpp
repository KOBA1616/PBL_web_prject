// Web Content Manager Implementation
#include "WebContentManager.h"
#include "html_base.h"
#include "css_styles.h"
#include "js_error_handling.h"
#include "js_core.h"
#include "js_joystick.h"

WebContentManager::WebContentManager() : debugMode_(false), verboseLogging_(false) {
}

String WebContentManager::getCompleteHTML() {
    String html;
    
    // Build complete HTML
    html = String(html_header);
    html += String(css_styles);
    html += String(html_body_start);
    
    // Add JavaScript modules in order
    html += String(js_error_handling);
    html += String(js_core);
    html += String(js_joystick);    // Add initialization script
    html += R"JS(
        // === INITIALIZATION ===
        document.addEventListener('DOMContentLoaded', function(event) {
            console.log('DOM Content Loaded - Starting system initialization');
            
            try {
                // DOM要素の確実な取得と確認
                if (!statusDisplay) {
                    console.error('statusDisplay not found!');
                    return;
                }
                if (!startButton) {
                    console.error('startButton not found!');
                    return;
                }
                if (!joystickBase) {
                    console.error('joystickBase not found!');
                    return;
                }
                
                // ★追加: システム状態変数の明示的初期化
                console.log('Initializing system state variables...');
                isSystemReady = false;
                isJoystickEnabled = false;
                if (typeof seenObjects !== 'undefined') {
                    seenObjects.clear();
                }
                console.log('✓ System state variables initialized');
                
                // 即座にステータス更新
                statusDisplay.textContent = 'Initializing...';
                console.log('Status display updated to Initializing...');
                
                // STARTボタンを即座に有効化
                startButton.disabled = false;
                console.log('START button enabled immediately');
                
                // 初期化処理を段階的に実行
                setTimeout(async () => {
                    try {
                        console.log('Starting component initialization...');
                        
                        // ジョイスティック初期化
                        const joystickInitialized = await initializeJoystick();
                        if (joystickInitialized) {
                            console.log('✓ Joystick initialization successful');
                        } else {
                            console.error('✗ Joystick initialization failed');
                            handleComponentError('Init', new Error('Joystick initialization failed'));
                        }                        // ボタンイベントリスナー設定
                        setupButtonEventListeners();
                        
                        // ★削除: 移動平均システムは削除されたため、呼び出しも削除
                        // initializeMovingAverage(); // REMOVED
                          // ネットワーク監視開始
                        startNetworkMonitoring();
                        
                        // ★追加: デバイス状態監視開始
                        startDeviceStatusMonitoring();
                        
                        // 接続テスト開始
                        startStatusPolling();
                        
                        console.log('System initialization completed');
                        
                    } catch (error) {
                        console.error('System initialization failed:', error);
                        handleComponentError('SystemInit', error);
                        
                        // エラー時もSTARTボタンを確実に有効化
                        if (startButton) {
                            startButton.disabled = false;
                            console.log('START button enabled despite initialization error');
                        }
                        if (statusDisplay) {
                            statusDisplay.textContent = 'Initialization failed. Press START to try again.';
                        }
                    }
                }, 100); // 短い遅延で確実な初期化
                
            } catch (error) {
                console.error('DOMContentLoaded error:', error);
                handleComponentError('DOMInit', error);
                
                // 緊急フォールバック
                setTimeout(() => {
                    const fallbackStart = document.getElementById('start');
                    const fallbackStatus = document.getElementById('status_display');
                    if (fallbackStart) {
                        fallbackStart.disabled = false;
                        console.log('Emergency fallback: START button enabled');
                    }
                    if (fallbackStatus) {
                        fallbackStatus.textContent = 'System error. Press START to begin.';
                    }
                }, 500);
            }
        });        function setupButtonEventListeners() {
            console.log('Setting up button event listeners...');
            if (startButton) {
                startButton.addEventListener('click', function(event) {
                    console.log('Start button clicked');
                    event.preventDefault();
                    
                    // ★追加: STARTボタン押下時にジョイスティックキューをクリア
                    clearJoystickQueue();
                    console.log('Joystick command queue cleared on START button press');
                    
                    // ★追加: システム状態をリセット
                    isJoystickEnabled = false;  // 一時的に無効化（サーバー応答で有効化される）
                    isSystemReady = false;
                    
                    sendControlCommand('start');
                });
                console.log('✓ Start button listener added');
            } else {
                console.warn('Start button not found');
            }
            
            if (stopButton) {
                stopButton.addEventListener('click', function(event) {
                    console.log('Stop button clicked');
                    event.preventDefault();
                    
                    // ★追加: STOPボタン押下時にもジョイスティックキューをクリア
                    clearJoystickQueue();
                    console.log('Joystick command queue cleared on STOP button press');
                    
                    // ★追加: システム状態を停止状態に設定
                    isJoystickEnabled = false;
                    isSystemReady = false;
                    
                    sendControlCommand('stop');
                });
                console.log('✓ Stop button listener added');
            } else {
                console.warn('Stop button not found');
            }
        }function startStatusPolling() {
            console.log('Starting status polling...');
            
            // 接続状態を即座に更新
            if (statusDisplay) {
                statusDisplay.textContent = 'Connecting...';
            }
            
            // 即座に接続テスト実行
            setTimeout(() => {
                console.log('Testing server connection...');
                testServerConnection();
            }, 50); // 非常に短い遅延で即座実行
            
            // より迅速な再試行メカニズム
            let connectionAttempts = 0;
            const quickPingInterval = setInterval(() => {
                connectionAttempts++;
                console.log(`Quick connection attempt ${connectionAttempts}`);
                testServerConnection(); // ping ではなく testServerConnection を使用
                
                if (connectionAttempts >= 3) {
                    clearInterval(quickPingInterval);
                    console.log('Quick attempts completed, switching to normal polling');
                    
                    // 通常ポーリングは減らす
                    setInterval(() => {
                        testServerConnection();
                    }, 15000); // 15秒間隔
                }
            }, 1000); // 1秒間隔で3回試行
        } // startStatusPolling 関数を正しく閉じる

        // Final initialization - 複数のフォールバック機能
        window.addEventListener('load', function() {
            console.log('Window loaded - Final initialization and multiple fallbacks');
            
            // 即座にフォールバック実行
            setTimeout(() => {
                console.log('Executing immediate fallback checks...');
                
                // START ボタンの強制有効化
                if (startButton) {
                    startButton.disabled = false;
                    console.log('Fallback: START button force-enabled');
                } else {
                    const fallbackStart = document.getElementById('start');
                    if (fallbackStart) {
                        fallbackStart.disabled = false;
                        console.log('Fallback: START button found and enabled via getElementById');
                    }
                }
                
                // ステータス表示の強制更新
                if (statusDisplay) {
                    if (statusDisplay.textContent.includes('Waiting for connection') || 
                        statusDisplay.textContent.includes('Initializing')) {
                        statusDisplay.textContent = 'Ready. Press START to begin.';
                        console.log('Fallback: Status updated from waiting state');
                    }
                } else {
                    const fallbackStatus = document.getElementById('status_display');
                    if (fallbackStatus) {
                        fallbackStatus.textContent = 'Ready. Press START to begin.';
                        console.log('Fallback: Status found and updated via getElementById');
                    }
                }
                
                // UI状態の正規化
                try {
                    updateUICalibrationStatus(false);
                    console.log('Fallback: UI state normalized');
                } catch (error) {
                    console.log('Fallback: updateUICalibrationStatus not available, manual UI setup');
                    
                    // 手動UI設定
                    const joystick = document.getElementById('joystick-base');
                    const stopBtn = document.getElementById('stop');
                    
                    if (joystick) joystick.style.opacity = 0.7;
                    if (stopBtn) stopBtn.disabled = true;
                }
                
                // 接続テストが未実行の場合の緊急テスト
                if (statusDisplay && statusDisplay.textContent.includes('Waiting for connection')) {
                    console.log('Emergency connection test...');
                    testServerConnection();
                }
                
            }, 200); // 即座実行
            
            /* // セカンダリフォールバック（1秒後） // Temporarily commented out for debugging
            setTimeout(() => { // L190
                console.log('Executing secondary fallback...');
                
                const elements = {
                    start: document.getElementById('start'),
                    status: document.getElementById('status_display'),
                    joystick: document.getElementById('joystick-base'),
                    stop: document.getElementById('stop')
                }; // L196 - Closes object literal
                
                if (elements.start && elements.start.disabled) {
                    elements.start.disabled = false;
                    console.log('Secondary fallback: START button enabled');
                } // Closes if
                
                if (elements.status && elements.status.textContent.includes('Waiting')) {
                    elements.status.textContent = 'System ready. Press START to begin.';
                    console.log('Secondary fallback: Status updated');
                } // Closes if
                
            }, 1000); // L219 - Closes setTimeout
            */
        }); // L220 - Closes window.addEventListener
    )JS";
    
    html += String(html_footer);
    
    if (debugMode_) {
        Serial.printf("[WebContentManager] Generated HTML size: %d bytes\n", html.length());
    }
    
    return html;
}

String WebContentManager::getMinimalHTML() {
    // デバッグ用の最小限HTML
    return R"HTML(
<!DOCTYPE html>
<html>
<head>
    <title>Pico W Debug</title>
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <h1>Debug Mode</h1>
    <button onclick="fetch('/control', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({action:'ping'})}).then(r=>r.json()).then(d=>alert(JSON.stringify(d)))">Test Connection</button>
    <div id="status">Ready for debug</div>
</body>
</html>
)HTML";
}

String WebContentManager::getHTMLBase() {
    return String(html_header) + String(html_body_start) + String(html_footer);
}

String WebContentManager::getCSSStyles() {
    return String(css_styles);
}

String WebContentManager::getJavaScriptCore() {
    return String(js_core);
}

String WebContentManager::getJavaScriptJoystick() {
    return String(js_joystick);
}

String WebContentManager::getJavaScriptErrorHandling() {
    return String(js_error_handling);
}
