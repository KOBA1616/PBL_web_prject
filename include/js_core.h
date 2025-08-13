// JavaScript Core Functions - 基本機能
#ifndef JS_CORE_H
#define JS_CORE_H

#include <Arduino.h>

const char js_core[] PROGMEM = R"JS(
        // === CORE VARIABLES ===
        let isDeviceBusy = false; // デバイス使用中状態を追跡
        let isRetrying = false; // ★追加: 再試行ループ中のフラグ
        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');
        const startButton = document.getElementById('start');
        const stopButton = document.getElementById('stop');
        const statusDisplay = document.getElementById('status_display');
        const connectionOverlay = document.getElementById('connection-overlay');
        const connectionStatusText = document.getElementById('connection-status-text');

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
        if (!connectionOverlay) handleComponentError('DOM', new Error('connection-overlay element not found'));
        if (!connectionStatusText) handleComponentError('DOM', new Error('connection-status-text element not found'));

        // === CORE FUNCTIONS ===
        function showConnectionOverlay(message) {
            connectionStatusText.innerHTML = message;
            connectionOverlay.classList.remove('hidden');
        }

        function hideConnectionOverlay() {
            connectionOverlay.classList.add('hidden');
        }

        function updateStatus(message) {
            try {
                const now = Date.now();
                
                // ステータス更新の間隔をチェック
                if (now - lastStatusUpdate < STATUS_UPDATE_THROTTLE && message === lastStatusMessage) {
                    return;
                }
                
                if (statusDisplay) {
                    statusDisplay.textContent = message;
                    
                    if (message.toLowerCase().includes('waiting') || 
                        message.toLowerCase().includes('connecting') ||
                        message.toLowerCase().includes('error')) {
                        statusDisplay.style.backgroundColor = '#f39c12';
                        statusDisplay.style.color = '#fff';
                        
                        if (startButton && !message.toLowerCase().includes('calibrated')) {
                            startButton.disabled = false;
                        }
                    } else {
                        statusDisplay.style.backgroundColor = '#e0e0e0';
                        statusDisplay.style.color = '#333';
                    }                }
                
                if (message !== 'Standby') {
                    logToSerial('debug', `Status updated: ${message}`);
                }
                
                lastStatusUpdate = now;
                lastStatusMessage = message;
            } catch (error) {
                handleComponentError('Status', error);
            }
        }
        let connectionState = {
            isOnline: true,
            lastSuccessTime: Date.now(),
            retryCount: 0,
            maxRetries: 3,
            baseTimeout: 5000,
            maxTimeout: 20000
        };
        
        let commandQueue = [];
        
        function sendControlCommand(command, data = {}, retryAttempt = 0) {
            try {
                // ★修正: 再試行ループ中の新規コマンドをブロック
                if (isRetrying && retryAttempt === 0) {
                    if (command !== 'joystick' && command !== 'ping') {
                        queueCommand(command, data);
                    }
                    return;
                }

                logToSerial('debug', `Sending command: ${command} (attempt ${retryAttempt + 1})`, null, 0, 0);
                
                if (command !== 'joystick' && command !== 'ping') {
                    updateStatus('Sending ' + command + ' command...');
                }
                
                let body = { action: command, ...data };
                
                const timeoutDuration = Math.min(
                    connectionState.baseTimeout + (retryAttempt * 2000),
                    connectionState.maxTimeout
                );
                
                const controller = new AbortController();
                const timeoutId = setTimeout(() => controller.abort(), timeoutDuration);

                fetch('/control', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json; charset=utf-8', 'Accept': 'application/json; charset=utf-8' },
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
                })
                .then(data => {
                    hideConnectionOverlay();
                    isRetrying = false; // ★追加: 成功時にリトライフラグをリセット
                    connectionState.isOnline = true;
                    connectionState.lastSuccessTime = Date.now();
                    connectionState.retryCount = 0;
                    
                    processCommandQueue();
                    
                    if (!data) {
                        updateStatus('Warning: Server returned empty response');
                        return;
                    }
                    
                    if (data.device_busy) {
                        updateStatus(data.status || '現在他デバイスが使用中。操作できません。');
                        disableAllControls();
                        isDeviceBusy = true;
                        return;
                    }
                    
                    if (data.stop_state) {
                        updateStatus(data.status || 'Motors stopped. Press START to re-enable.');
                        updateUICalibrationStatus(false);
                        return;
                    }
                    
                    if (data.controller_ip || data.is_controller) {
                        enableAllControls();
                    }

                    if (command === 'joystick') {
                        if (body.x === 0 && body.y === 0) updateStatus('Standby');
                    } else if (command === 'ping') {
                        if (isDeviceBusy && !data.device_busy) {
                            updateStatus('制御権が解放されました。ページをリロードします...');
                            setTimeout(() => location.reload(), 1000);
                            return;
                        }
                        console.log('Ping successful - preserving current status');
                        if (data.calibrated !== undefined) updateUICalibrationStatus(data.calibrated);
                    } else if (data.status && data.status !== 'ping_ok') {
                        updateStatus(data.status);
                    } else if (command !== 'joystick' && command !== 'ping') {
                        updateStatus(command + ' command sent, no specific status.');
                    }
                    
                    if (data && (typeof data.calibrated !== 'undefined' || typeof data.motors_enabled !== 'undefined' || typeof data.stop_state !== 'undefined')) {
                        const isCalibrated = data.calibrated || false;
                        const motorsEnabled = data.motors_enabled || false;
                        const stopState = data.stop_state || false;
                        
                        if (stopState) {
                            updateUICalibrationStatus(false);
                            if (startButton) startButton.disabled = false;
                            if (stopButton) stopButton.disabled = true;
                        } else if (motorsEnabled && isCalibrated) {
                            updateUICalibrationStatus(true);
                        } else {
                            updateUICalibrationStatus(false);
                        }
                    } else if (data && typeof data.calibrated !== 'undefined') {
                        updateUICalibrationStatus(data.calibrated);
                    }
                }).catch((error) => {
                    clearTimeout(timeoutId);
                    connectionState.retryCount++;
                    
                    const shouldRetry = retryAttempt < connectionState.maxRetries;
                    
                    if (shouldRetry) {
                        isRetrying = true; // ★追加: 再試行開始
                        const retryDelay = Math.min(1000 * Math.pow(2, retryAttempt), 8000);
                        const msg = `サーバーとの接続が切れました。<br>${Math.round(retryDelay/1000)}秒後に再接続します... (試行 ${retryAttempt + 1}/${connectionState.maxRetries})`;
                        showConnectionOverlay(msg);
                        
                        setTimeout(() => sendControlCommand(command, data, retryAttempt + 1), retryDelay);
                        return;
                    }
                    
                    isRetrying = false; // ★追加: 最終試行失敗時にリセット
                    connectionState.isOnline = false;
                    handleComponentError('Network', error, {command, data, retryAttempt});
                    
                    let errorMessage = 'サーバーに接続できません。<br>Wi-Fiを確認し、ページを再読み込みしてください。';
                    showConnectionOverlay(errorMessage);
                    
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
                
                const timeoutDuration = connectionState.isOnline ? 3000 : 8000;
                const controller = new AbortController();
                const timeoutId = setTimeout(() => controller.abort(), timeoutDuration);
                
                fetch('/control', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({ action: 'ping' }),
                    signal: controller.signal
                })
                .then(response => {
                    clearTimeout(timeoutId);
                    if (response.ok) return response.json();
                    throw new Error(`Server returned status ${response.status}`);
                })
                .then(data => {
                    console.log('Server connection successful:', data);
                    hideConnectionOverlay(); // ★追加: 接続成功時にオーバーレイを隠す
                    
                    connectionState.isOnline = true;
                    connectionState.lastSuccessTime = Date.now();
                    connectionState.retryCount = 0;
                    
                    processCommandQueue();
                    
                    if (data.ping_response) {
                        console.log('Ping response received - preserving current status display');
                        if (data.calibrated !== undefined) updateUICalibrationStatus(data.calibrated);
                        if (data.calibrated && !data.device_busy) enableAllControls();
                        return;
                    }
                    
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
                    
                    if (startButton && startButton.disabled && !data.motors_enabled) {
                        startButton.disabled = false;
                    }
                })
                .catch(error => {
                    clearTimeout(timeoutId);
                    console.error('Connection test failed:', error);
                    // ★ここではオーバーレイを表示しない。sendControlCommandのcatchで処理されるため
                });
            } catch (error) {
                console.error('testServerConnection error:', error);
                handleComponentError('ConnectionTest', error);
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
        
        function checkDeviceStatus() {
            // 定期的にデバイス状態をチェック
            sendControlCommand('ping');
        }
        
        // ★追加: 初期化時にデバイス状態チェックを開始
        function startDeviceStatusMonitoring() {
            // 10秒ごとにデバイス状態をチェック
            setInterval(checkDeviceStatus, 10000);
            
            // 初回チェック
            setTimeout(checkDeviceStatus, 1000);
        }
        
        // === DEBUG AND LOGGING UTILITIES ===
        function logToSerial(level, message, data = null, indent = 0, maxDepth = 2) {
            // シリアルデバッグ出力
            if (typeof message !== 'string') {
                message = JSON.stringify(message);
            }
            
            // インデント処理
            let indentStr = ' '.repeat(indent * 2);
            
            // データの深さ制限付き表示
            let dataStr = '';
            if (data !== null) {
                try {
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
            
            // シリアル出力
            console.log(`${indentStr}[${level}] ${message}${dataStr}`);
        }
)JS";

#endif // JS_CORE_H
