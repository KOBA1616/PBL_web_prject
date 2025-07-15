// JavaScript Core Functions - 基本機能
#ifndef JS_CORE_H
#define JS_CORE_H

#include <Arduino.h>

const char js_core[] PROGMEM = R"JS(
        // === CORE VARIABLES ===
        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');
        const startButton = document.getElementById('start');
        const stopButton = document.getElementById('stop');
        const statusDisplay = document.getElementById('status_display');

        // ★追加: システム状態管理変数（早期初期化）
        let isSystemReady = false;
        let isJoystickEnabled = false;
        let seenObjects = new Set(); // 循環参照検出用

        // ★追加: ステータス表示制御変数（ちらつき軽減）
        let lastStatusUpdate = 0;
        let lastStatusMessage = '';
        const STATUS_UPDATE_THROTTLE = 500; // 500ms間隔でステータス更新を制限

        // Verify elements exist and log missing ones
        if (!joystickBase) handleComponentError('DOM', new Error('joystick-base element not found'));
        if (!joystickHandle) handleComponentError('DOM', new Error('joystick-handle element not found')); 
        if (!startButton) handleComponentError('DOM', new Error('start button element not found'));
        if (!stopButton) handleComponentError('DOM', new Error('stop button element not found'));
        if (!statusDisplay) handleComponentError('DOM', new Error('status_display element not found'));

        // === CORE FUNCTIONS ===
        function updateStatus(message) {
            try {
                const now = Date.now();
                
                // ステータス更新の間隔をチェック
                if (now - lastStatusUpdate < STATUS_UPDATE_THROTTLE && message === lastStatusMessage) {
                    // 前回と同じメッセージで、かつ間隔内の場合は更新をスキップ
                    return;
                }
                
                if (statusDisplay) {
                    statusDisplay.textContent = message;
                    
                    // ★修正: 用途別の背景色分類
                    const msgLower = message.toLowerCase();
                    
                    // エラー関係：背景オレンジ
                    if (msgLower.includes('error') || 
                        msgLower.includes('timeout') || 
                        msgLower.includes('failed') || 
                        msgLower.includes('warning') ||
                        msgLower.includes('デバイスが使用中') ||
                        msgLower.includes('device_busy')) {
                        statusDisplay.style.backgroundColor = '#f39c12';  // オレンジ
                        statusDisplay.style.color = '#fff';
                    }
                    // 接続関係：水色
                    else if (msgLower.includes('connecting') || 
                             msgLower.includes('connection') || 
                             msgLower.includes('waiting') ||
                             msgLower.includes('restored') ||
                             msgLower.includes('offline') ||
                             msgLower.includes('retrying')) {
                        statusDisplay.style.backgroundColor = '#3498db';  // 水色
                        statusDisplay.style.color = '#fff';
                    }
                    // 初期動作関係：黄緑
                    else if (msgLower.includes('ready') || 
                             msgLower.includes('calibrat') || 
                             msgLower.includes('system') ||
                             msgLower.includes('start') ||
                             msgLower.includes('standby') ||
                             msgLower.includes('enable')) {
                        statusDisplay.style.backgroundColor = '#2ecc71';  // 黄緑
                        statusDisplay.style.color = '#fff';
                    }
                    // コマンド関係：グレー
                    else if (msgLower.includes('sending') || 
                             msgLower.includes('command') || 
                             msgLower.includes('sent') ||
                             msgLower.includes('stop') ||
                             msgLower.includes('motor')) {
                        statusDisplay.style.backgroundColor = '#95a5a6';  // グレー
                        statusDisplay.style.color = '#fff';
                    }
                    // デフォルト：薄いグレー
                    else {
                        statusDisplay.style.backgroundColor = '#e0e0e0';  // 薄いグレー
                        statusDisplay.style.color = '#333';
                    }
                    
                    // Keep START button enabled during connection attempts
                    if (startButton && !msgLower.includes('calibrated')) {
                        startButton.disabled = false;
                    }
                }
                
                // ★修正: デバッグログも制限（ちらつき時のログ量軽減）
                if (message !== 'Standby') { // Standbyメッセージはログ出力しない
                    logDebugData('debug', `Status updated: ${message}`);
                }
                
                // ステータス更新情報を保存
                lastStatusUpdate = now;
                lastStatusMessage = message;
            } catch (error) {
                handleComponentError('Status', error);
            }
        }        // Connection state management
        let connectionState = {
            isOnline: true,
            lastSuccessTime: Date.now(),
            retryCount: 0,
            maxRetries: 3,
            baseTimeout: 5000,  // ★変更: 3000ms -> 5000ms
            maxTimeout: 20000 // ★変更: 15000ms -> 20000ms
        };
        
        // Command queue for offline scenarios
        let commandQueue = [];
        
        function sendControlCommand(command, data = {}, retryAttempt = 0) {
            try {
                // ★追加: ジョイスティックコマンドの制御
                if (command === 'joystick' && !isJoystickEnabled) {
                    console.log('Joystick command blocked - system not ready');
                    return; // ジョイスティックが無効な場合はコマンドを送信しない
                }
                
                logDebugData('debug', `Sending command: ${command} (attempt ${retryAttempt + 1})`, null, 0, 0);
                
                if (command !== 'joystick') {
                    updateStatus('Sending ' + command + ' command...');
                }
                
                let body = { action: command, ...data };
                
                // Dynamic timeout based on connection state and retry attempts
                const timeoutDuration = Math.min(
                    connectionState.baseTimeout + (retryAttempt * 2000),
                    connectionState.maxTimeout
                );
                
                const controller = new AbortController();
                const timeoutId = setTimeout(() => controller.abort(), timeoutDuration);                fetch('/control', {
                    method: 'POST',
                    headers: {
                        'Content-Type': 'application/json; charset=utf-8',
                        'Accept': 'application/json; charset=utf-8'
                    },
                    body: JSON.stringify(body),
                    signal: controller.signal
                }).then(response => {
                    clearTimeout(timeoutId);
                    if (!response.ok) {
                        return response.json().catch(() => response.text()).then(errData => {
                            throw new Error(`HTTP error ${response.status}: ${typeof errData === 'string' ? errData : (errData.status || JSON.stringify(errData))}`);
                        });
                    }
                    return response.json();
                })                .then(data => {
                    // Success - reset connection state
                    connectionState.isOnline = true;
                    connectionState.lastSuccessTime = Date.now();
                    connectionState.retryCount = 0;
                    
                    // Process queued commands if any
                    processCommandQueue();
                    
                    console.log('Success:', data);
                    if (!data) {
                        updateStatus('Warning: Server returned empty response');
                        return;
                    }
                    
                    // ★追加: デバイス制御状態のチェック
                    if (data.device_busy) {
                        updateStatus(data.status || '現在他デバイスが使用中。操作できません。');
                        disableAllControls();
                        return;
                    }
                    
                    // ★追加: Stop状態の処理
                    if (data.stop_state) {
                        updateStatus(data.status || 'Motors stopped. Press START to re-enable.');
                        updateUICalibrationStatus(false); // UIを停止状態に設定
                        console.log('Stop state detected - UI disabled until START pressed');
                        return;
                    }
                    
                    // 制御権を取得した場合、コントロールを有効化
                    if (data.controller_ip || data.is_controller) {
                        enableAllControls();
                    }                    if (command === 'joystick') {
                        if (body.x === 0 && body.y === 0) {
                            updateStatus('Standby');
                        } else {
                            // ★修正: ジョイスティック操作中はステータス更新を控える（ちらつき軽減）
                            // ステータス表示を更新せず、サイレント処理
                        }
                    } else if (command === 'ping') {
                        // ★追加: ping応答時はステータス表示を更新しない
                        console.log('Ping successful - preserving current status');
                        // UI状態のみ更新
                        if (data.calibrated !== undefined) {
                            updateUICalibrationStatus(data.calibrated);
                        }
                    } else if (data.status && data.status !== 'ping_ok') {
                        updateStatus(data.status);
                    } else if (command !== 'joystick' && command !== 'ping') {
                        updateStatus(command + ' command sent, no specific status.');
                    }
                    
                    // Update UI based on calibration status and motor enable status
                    if (data && (typeof data.calibrated !== 'undefined' || typeof data.motors_enabled !== 'undefined' || typeof data.stop_state !== 'undefined')) {
                        const isCalibrated = data.calibrated || false;
                        const motorsEnabled = data.motors_enabled || false;
                        const stopState = data.stop_state || false; // ★追加: Stop状態フラグ
                        
                        // ★修正: Stop状態を考慮したUI更新
                        if (stopState) {
                            // Stop状態：ジョイスティック無効化、Startボタン有効化
                            console.log('UI: Stop state detected - disabling joystick, enabling START button');
                            updateUICalibrationStatus(false); // ジョイスティック無効化
                            if (startButton) startButton.disabled = false; // Startボタン強制有効化
                            if (stopButton) stopButton.disabled = true;   // Stopボタン無効化
                        } else if (motorsEnabled && isCalibrated) {
                            // 通常動作状態：すべて有効
                            console.log('UI: Normal operation state - enabling all controls');
                            updateUICalibrationStatus(true);
                        } else if (isCalibrated) {
                            // キャリブレーション済みだがモーター無効状態
                            console.log('UI: Calibrated but motors disabled');
                            updateUICalibrationStatus(false);
                        } else {
                            // 未キャリブレーション状態
                            console.log('UI: Not calibrated state');
                            updateUICalibrationStatus(false);
                        }
                    } else if (data && typeof data.calibrated !== 'undefined') {
                        // 従来の処理（互換性のため残す）
                        updateUICalibrationStatus(data.calibrated);
                    }
                }).catch((error) => {
                    clearTimeout(timeoutId);
                    connectionState.retryCount++;
                    
                    // Determine if we should retry
                    const shouldRetry = retryAttempt < connectionState.maxRetries && 
                                       (error.name === 'AbortError' || 
                                        error.message.includes('NetworkError') || 
                                        error.message.includes('Failed to fetch'));
                    
                    if (shouldRetry) {
                        const retryDelay = Math.min(1000 * Math.pow(2, retryAttempt), 8000); // Exponential backoff, max 8s
                        console.log(`Retrying command ${command} in ${retryDelay}ms (attempt ${retryAttempt + 2})`);
                        
                        updateStatus(`Connection error. Retrying in ${Math.round(retryDelay/1000)}s...`);
                        
                        setTimeout(() => {
                            sendControlCommand(command, data, retryAttempt + 1);
                        }, retryDelay);
                        
                        return; // Don't process error handling below
                    }
                    
                    // Mark as offline after max retries
                    connectionState.isOnline = false;
                    
                    handleComponentError('Network', error, {command, data, retryAttempt});
                    
                    // Enhanced error type detection
                    let errorMessage = 'Unknown error occurred';
                    if (error.name === 'AbortError') {
                        errorMessage = `Request timeout (${timeoutDuration/1000}s) - connection unstable`;
                    } else if (error.message.includes('NetworkError') || error.message.includes('Failed to fetch')) {
                        errorMessage = 'Network connection lost - check Wi-Fi';
                        // Queue non-joystick commands for later retry
                        if (command !== 'joystick') {
                            queueCommand(command, data);
                        }
                    } else {
                        errorMessage = error.message;
                    }
                    
                    updateStatus(`Error: ${errorMessage}`);
                    
                    // Special handling for joystick commands - continue trying
                    if (command === 'joystick' && error.name !== 'AbortError') {
                        setTimeout(() => {
                            if (!connectionState.isOnline) {
                                sendControlCommand(command, data, 0); // Reset retry count for joystick
                            }
                        }, 2000);
                    }
                    
                    // Revert UI to safe state on persistent error
                    if (retryAttempt >= connectionState.maxRetries) {
                        updateUICalibrationStatus(false);
                    }
                });
            } catch (error) {
                handleComponentError('SendCommand', error, {command, data});
            }
        }
        
        // Command queue management functions
        function queueCommand(command, data) {
            // ★修正: ジョイスティックコマンドはキューに追加しない
            if (command === 'joystick') {
                console.log('Joystick command not queued - real-time control only');
                return;
            }
            
            commandQueue.push({command, data, timestamp: Date.now()});
            console.log(`Command ${command} queued. Queue length: ${commandQueue.length}`);
            
            // Limit queue size to prevent memory issues
            if (commandQueue.length > 10) {
                commandQueue.shift(); // Remove oldest command
                console.log('Command queue size limited, oldest command removed');
            }
        }
        
        function processCommandQueue() {
            if (commandQueue.length === 0) return;
            
            console.log(`Processing ${commandQueue.length} queued commands`);
            const commands = [...commandQueue]; // Copy array
            commandQueue = []; // Clear queue
            
            commands.forEach((item, index) => {
                setTimeout(() => {
                    console.log(`Executing queued command: ${item.command}`);
                    sendControlCommand(item.command, item.data, 0);
                }, index * 500); // Stagger commands by 500ms
            });
        }
        
        // Network state monitoring
        function startNetworkMonitoring() {
            // Check connection state periodically            // ★修正: 接続監視頻度をさらに軽減（不要なping表示を防止）
            setInterval(() => {
                const now = Date.now();
                const timeSinceLastSuccess = now - connectionState.lastSuccessTime;
                
                // ★変更: 接続チェック間隔を60秒に延長（ちらつき軽減）
                if (timeSinceLastSuccess > 60000 && connectionState.isOnline) {
                    console.log('Checking connection health...');
                    testServerConnection();
                }
            }, 30000); // ★変更: チェック間隔を30秒に延長
            
            // Browser online/offline detection
            window.addEventListener('online', function() {
                console.log('Browser detected online');
                updateStatus('Connection restored - processing queued commands...');
                connectionState.isOnline = true;
                connectionState.retryCount = 0;
                setTimeout(processCommandQueue, 1000);
            });
            
            window.addEventListener('offline', function() {
                console.log('Browser detected offline');
                updateStatus('Network offline - commands will be queued');
                connectionState.isOnline = false;
            });
        }
        
        function updateUICalibrationStatus(calibrated) {
            try {
                console.log(`Updating UI calibration status: ${calibrated}`);
                
                // ★追加: ジョイスティック有効状態を更新
                isJoystickEnabled = calibrated;
                isSystemReady = calibrated;
                
                if (calibrated) {
                    // キャリブレーション完了状態
                    if (joystickBase) {
                        joystickBase.style.opacity = 1;
                        console.log('Joystick enabled (opacity = 1)');
                    }
                    if (stopButton) {
                        stopButton.disabled = false;
                        console.log('STOP button enabled');
                    }
                    if (startButton) {
                        startButton.disabled = true;
                        console.log('START button disabled (calibrated)');
                    }
                } else {
                    // 未キャリブレーション状態
                    // ★追加: システム停止時にキューをクリア
                    clearJoystickQueue();
                    
                    if (joystickBase) {
                        joystickBase.style.opacity = 0.6;
                        console.log('Joystick dimmed (opacity = 0.6)');
                    }
                    if (stopButton) {
                        stopButton.disabled = true;
                        console.log('STOP button disabled');
                    }
                    if (startButton) {
                        startButton.disabled = false;
                        console.log('START button enabled (not calibrated)');
                    }
                }
                
                // DOM要素が見つからない場合の直接取得
                if (!joystickBase || !startButton || !stopButton) {
                    console.log('Retrying with getElementById...');
                    
                    const fallbackJoystick = document.getElementById('joystick-base');
                    const fallbackStart = document.getElementById('start');
                    const fallbackStop = document.getElementById('stop');
                    
                    if (fallbackJoystick) {
                        fallbackJoystick.style.opacity = calibrated ? 1 : 0.6;
                        console.log(`Fallback joystick opacity set to ${calibrated ? 1 : 0.6}`);
                    }
                    if (fallbackStart) {
                        fallbackStart.disabled = calibrated;
                        console.log(`Fallback START button ${calibrated ? 'disabled' : 'enabled'}`);
                    }
                    if (fallbackStop) {
                        fallbackStop.disabled = !calibrated;
                        console.log(`Fallback STOP button ${calibrated ? 'enabled' : 'disabled'}`);
                    }
                }
            } catch (error) {
                console.error('updateUICalibrationStatus error:', error);
                handleComponentError('UIUpdate', error);
                
                // エラー時の緊急フォールバック
                try {
                    const emergencyStart = document.getElementById('start');
                    if (emergencyStart) {
                        emergencyStart.disabled = false;
                        console.log('Emergency: START button enabled due to UI update error');
                    }
                } catch (e) {
                    console.error('Emergency fallback failed:', e);
                }
            }
        }        // ★修正: 接続テスト時のステータス表示を改善
        function testServerConnection() {
            try {
                console.log('Testing connection to server...');
                // ★変更: 接続テスト中のステータス表示を控えめに
                // updateStatus('Connecting to server...'); // コメントアウト
                
                // Use adaptive timeout based on connection state
                const timeoutDuration = connectionState.isOnline ? 3000 : 8000;
                const controller = new AbortController();
                const timeoutId = setTimeout(() => controller.abort(), timeoutDuration);
                
                fetch('/control', {
                    method: 'POST',
                    headers: {
                        'Content-Type': 'application/json',
                    },
                    body: JSON.stringify({ action: 'ping' }),
                    signal: controller.signal
                })
                .then(response => {
                    clearTimeout(timeoutId);
                    console.log('Server response status:', response.status);
                    if (response.ok) {
                        return response.json();
                    } else {
                        throw new Error(`Server returned status ${response.status}`);
                    }
                })                .then(data => {
                    console.log('Server connection successful:', data);
                    
                    // Update connection state
                    connectionState.isOnline = true;
                    connectionState.lastSuccessTime = Date.now();
                    connectionState.retryCount = 0;
                    
                    // Process any queued commands
                    processCommandQueue();
                    
                    // ★修正: ping応答時はステータス表示を上書きしない
                    if (data.ping_response) {
                        // ping応答の場合、現在のステータスを保持してシステム状態のみ更新
                        console.log('Ping response received - preserving current status display');
                        
                        // UI状態の更新のみ（ステータステキストは変更しない）
                        if (data.calibrated !== undefined) {
                            updateUICalibrationStatus(data.calibrated);
                        }
                        
                        // 必要に応じてコントロールの有効化
                        if (data.calibrated && !data.device_busy) {
                            enableAllControls();
                        }
                        
                        return; // ステータス表示の更新をスキップ
                    }
                    
                    // 通常のコマンド応答時のUI更新（ping以外）
                    if (data.calibrated && data.motors_enabled) {
                        updateStatus('Connected. System ready. ESCs calibrated.');
                        updateUICalibrationStatus(true);
                    } else if (data.calibrated) {
                        updateStatus('Connected. ESCs calibrated. Press Start to enable motors.');
                        updateUICalibrationStatus(false);
                    } else {
                        updateStatus('Connected. Press START to calibrate ESCs.');
                        updateUICalibrationStatus(false);
                    }
                    
                    // 接続成功時も START ボタンは有効に保つ
                    if (startButton && startButton.disabled && !data.motors_enabled) {
                        startButton.disabled = false;
                        console.log('START button kept enabled for manual operation');
                    }
                })
                .catch(error => {
                    clearTimeout(timeoutId);
                    console.error('Connection test failed:', error);
                    
                    // エラー時の確実なフォールバック
                    let errorMessage = 'Connection failed. ';
                    if (error.name === 'AbortError') {
                        errorMessage += 'Server timeout. ';
                    } else if (error.message.includes('Failed to fetch')) {
                        errorMessage += 'Network error. ';
                    }
                    errorMessage += 'Press START to try manual operation.';
                    
                    updateStatus(errorMessage);
                    
                    // エラー時の UI 状態設定
                    updateUICalibrationStatus(false);
                    
                    // START ボタンを確実に有効化
                    if (startButton) {
                        startButton.disabled = false;
                        console.log('START button enabled despite connection failure');
                    }
                    
                    // ジョイスティックを半透明に（操作不可状態）
                    if (joystickBase) {
                        joystickBase.style.opacity = 0.5;
                    }
                });
            } catch (error) {
                console.error('testServerConnection error:', error);
                handleComponentError('ConnectionTest', error);
                  // 例外発生時の緊急フォールバック
                updateStatus('Connection error. Press START to begin.');
                if (startButton) {
                    startButton.disabled = false;
                    console.log('Emergency: START button enabled after exception');
                }
            }
        }
        
        // ★削除: sendSmoothJoystickCommand と関連する移動平均システムをすべて削除
        // === MOVING AVERAGE SYSTEM FOR PULSE SMOOTHING === (REMOVED)
        // function calculateMovingAverage(...) (REMOVED)
        // function generateSmoothCommand(...) (REMOVED)
        // function getCompensatedCommand(...) (REMOVED)
        // function initializeMovingAverage(...) (REMOVED)
        // function sendSmoothJoystickCommand(...) (REMOVED)

        // ★追加: デバイス制御のための関数群
        function disableAllControls() {
            try {
                // ★追加: システム状態とキューのクリア
                isJoystickEnabled = false;
                isSystemReady = false;
                clearJoystickQueue();
                
                // ジョイスティックを無効化
                if (joystickBase) {
                    joystickBase.style.pointerEvents = 'none';
                    joystickBase.style.opacity = '0.3';
                }
                
                // コントロールボタンを無効化
                if (startButton) startButton.disabled = true;
                if (stopButton) stopButton.disabled = true;
                
                console.log('All controls disabled due to device conflict');
            } catch (error) {
                console.error('Error disabling controls:', error);
            }
        }
        
        function enableAllControls() {
            try {
                // ★追加: システム状態の更新（ただしキャリブレーション状態に応じて）
                // ここでは isJoystickEnabled は updateUICalibrationStatus で管理
                
                // ジョイスティックを有効化
                if (joystickBase) {
                    joystickBase.style.pointerEvents = 'auto';
                    joystickBase.style.opacity = '1';
                }
                
                // コントロールボタンを有効化（キャリブレーション状態に応じて）
                if (startButton) startButton.disabled = false;
                if (stopButton) stopButton.disabled = false;
                
                console.log('All controls enabled - device has control');
            } catch (error) {
                console.error('Error enabling controls:', error);
            }
        }
        
        // ★追加: ジョイスティックキューをクリアする関数
        function clearJoystickQueue() {
            try {
                // コマンドキューからジョイスティック関連のコマンドを削除
                const originalLength = commandQueue.length;
                commandQueue = commandQueue.filter(item => item.command !== 'joystick');
                
                if (originalLength !== commandQueue.length) {
                    console.log(`Cleared ${originalLength - commandQueue.length} joystick commands from queue`);
                }
                
                // 追加の処理：進行中のジョイスティック処理があれば停止
                // （ここでは基本的なクリアのみ実装）
                console.log('Joystick command queue cleared');
            } catch (error) {
                console.error('Error clearing joystick queue:', error);
            }
        }
        
        function checkDeviceStatus() {
            // 定期的にデバイス状態をチェック
            sendControlCommand('ping');
        }
        
        // ★追加: 初期化時にデバイス状態チェックを開始
        function startDeviceStatusMonitoring() {
            // ★追加: 初期状態設定
            isJoystickEnabled = false;
            isSystemReady = false;
            clearJoystickQueue(); // 初期化時にキューをクリア
            
            // 10秒ごとにデバイス状態をチェック
            setInterval(checkDeviceStatus, 10000);
            
            // 初回チェック
            setTimeout(checkDeviceStatus, 1000);
        }
        
        // === DEBUG AND LOGGING UTILITIES ===
        function logDebugData(level, message, data = null, indent = 0, maxDepth = 2) {
            // デバッグデータ出力（コンソールのみ）
            if (typeof message !== 'string') {
                message = JSON.stringify(message);
            }
            
            // インデント処理
            let indentStr = ' '.repeat(indent * 2);
            
            // データの深さ制限付き表示
            let dataStr = '';
            if (data !== null) {
                try {
                    // ★修正: 各関数呼び出しで seenObjects をリセット
                    seenObjects.clear();
                    
                    if (typeof data === 'object') {
                        dataStr = ' ' + JSON.stringify(data, (key, value) => {
                            // 循環参照対策
                            if (typeof value === 'object' && value !== null) {
                                if (seenObjects.has(value)) {
                                    return '[Circular]';
                                }
                                seenObjects.add(value);
                            }
                            return value;
                        }, 2);
                    } else {
                        dataStr = ' ' + String(data);
                    }
                } catch (e) {
                    dataStr = ' [Error serializing data]';
                }
            }
            
            // コンソール出力のみ（サーバーには送信しない）
            console.log(`${indentStr}[${level}] ${message}${dataStr}`);
        }
)JS";

#endif // JS_CORE_H
