// Web Client - Unified JavaScript (WebSocket Version)
// 統合クライアントサイドJavaScript: Core + Joystick + Error Handling
#ifndef WEB_CLIENT_H
#define WEB_CLIENT_H

#include <Arduino.h>

const char web_client_js[] PROGMEM = R"JS(
    // ========================================
    // SECTION 1: CORE VARIABLES & WEBSOCKET
    // ========================================
    
    // DOM Elements
    const startButton = document.getElementById('start');
    const stopButton = document.getElementById('stop');
    const statusDisplay = document.getElementById('status_display');
    const connectionOverlay = document.getElementById('connection-overlay');
    const joystickBase = document.getElementById('joystick-base');
    const joystickHandle = document.getElementById('joystick-handle');
    
    // State tracking
    let isCalibrated = false;
    let motorState = 0; // 0=STOPPED, 1=RUNNING, 2=REDUCED_POWER, 3=EMERGENCY_STOP
    
    // WebSocket connection
    let ws = null;
    let wsReconnectAttempts = 0;
    const MAX_WS_RECONNECT_ATTEMPTS = 5;
    const WS_RECONNECT_DELAY_MS = 2000;
    let lastPongTime = Date.now();
    let pingInterval = null;
    const PING_INTERVAL_MS = 1000; // Very fast heartbeat (1 second) for quick disconnect detection

    // === WEBSOCKET CONNECTION ===
    function connectWebSocket() {
        const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';

        // Handle local file execution or missing hostname
        let hostname = window.location.hostname;
        if (!hostname || hostname === '') {
            hostname = '192.168.42.1'; // Default to Pico W static IP
            console.log('⚠️ Local file detected. Defaulting to IP:', hostname);
        }

        const wsUrl = protocol + '//' + hostname + ':81/';
        
        console.log('=== WebSocket Connection Attempt ===');
        console.log('Protocol:', protocol);
        console.log('Hostname:', window.location.hostname);
        console.log('Target Host:', hostname);
        console.log('Full URL:', wsUrl);
        console.log('Attempt number:', wsReconnectAttempts + 1);
        
        if (statusDisplay) {
            statusDisplay.textContent = 'WebSocket接続中... (' + wsUrl + ')';
        }
        
        try {
            ws = new WebSocket(wsUrl);
            console.log('WebSocket object created successfully');
        } catch (error) {
            console.error('FATAL: Failed to create WebSocket:', error);
            if (connectionOverlay) {
                connectionOverlay.classList.remove('hidden');
            }
            if (statusDisplay) {
                statusDisplay.textContent = 'WebSocket接続エラー: ' + error.message;
            }
            return;
        }
        
        ws.onopen = function() {
            console.log('✅ WebSocket connected successfully!');
            console.log('Connection state:', ws.readyState);
            wsReconnectAttempts = 0;
            if (connectionOverlay) {
                connectionOverlay.classList.add('hidden');
            }
            if (statusDisplay) {
                statusDisplay.textContent = 'サーバーに接続しました';
            }
            
            // Start ping/pong heartbeat
            if (pingInterval) clearInterval(pingInterval);
            pingInterval = setInterval(() => {
                if (ws && ws.readyState === WebSocket.OPEN) {
                    ws.send(JSON.stringify({ action: 'ping' }));
                    console.log('PING sent');
                }
            }, PING_INTERVAL_MS);
            
            // Check system status on connection
            checkSystemStatus();
        };
        
        ws.onmessage = function(event) {
            try {
                const data = JSON.parse(event.data);
                console.log('WebSocket message:', data);
                
                // Handle PONG response
                if (data.action === 'pong') {
                    lastPongTime = Date.now();
                    console.log('PONG received');
                    return;
                }
                
                // Update UI based on server messages
                if (data.status) {
                    if (statusDisplay) {
                        // 補助情報（state_code/connection）があれば括弧で併記
                        const code = data.state_code ? String(data.state_code) : '';
                        const conn = data.connection ? String(data.connection) : '';
                        let extra = '';
                        if (code && conn) extra = ` (${code}/${conn})`;
                        else if (code) extra = ` (${code})`;
                        else if (conn) extra = ` (${conn})`;
                        statusDisplay.textContent = data.status + extra;
                    }
                }
                
                // Update state
                if (data.calibrated !== undefined) {
                    isCalibrated = data.calibrated;
                }
                if (data.motor_state !== undefined) {
                    motorState = data.motor_state;
                }
            } catch (error) {
                console.error('Error parsing WebSocket message:', error);
            }
        };
        
        ws.onerror = function(error) {
            console.error('❌ WebSocket error occurred:', error);
            console.error('WebSocket state:', ws ? ws.readyState : 'undefined');
            console.error('Error type:', error.type);
            console.error('Error target:', error.target);
            if (statusDisplay) {
                statusDisplay.textContent = 'WebSocket接続エラー (詳細はコンソール参照)';
            }
        };
        
        ws.onclose = function(event) {
            console.log('❌ WebSocket disconnected');
            console.log('Close code:', event.code);
            console.log('Close reason:', event.reason);
            console.log('Was clean:', event.wasClean);
            
            if (pingInterval) {
                clearInterval(pingInterval);
                pingInterval = null;
            }
            
            // Attempt reconnection
            if (wsReconnectAttempts < MAX_WS_RECONNECT_ATTEMPTS) {
                wsReconnectAttempts++;
                if (connectionOverlay) {
                    connectionOverlay.classList.remove('hidden');
                }
                if (statusDisplay) {
                    // Show "接続中" for first attempt, "再接続中" for subsequent attempts
                    if (wsReconnectAttempts === 1) {
                        statusDisplay.textContent = 'WebSocket接続中...';
                    } else {
                        statusDisplay.textContent = `再接続中... (${wsReconnectAttempts}/${MAX_WS_RECONNECT_ATTEMPTS})`;
                    }
                }
                
                console.log(`⏳ Reconnection attempt ${wsReconnectAttempts}/${MAX_WS_RECONNECT_ATTEMPTS} in ${WS_RECONNECT_DELAY_MS}ms`);
                setTimeout(() => {
                    connectWebSocket();
                }, WS_RECONNECT_DELAY_MS);
            } else {
                console.error('❌ Max reconnection attempts reached. Giving up.');
                // Show offline mode instead of blocking overlay
                if (connectionOverlay) {
                    connectionOverlay.classList.add('hidden');
                }
                if (statusDisplay) {
                    statusDisplay.textContent = '未接続 (オフライン表示モード)';
                    statusDisplay.style.backgroundColor = '#ffcccc';
                }
            }
        };
    }

    // === WEBSOCKET COMMAND FUNCTION ===
    function sendWebSocketCommand(action, data = {}) {
        if (!ws || ws.readyState !== WebSocket.OPEN) {
            console.error('WebSocket not connected');
            if (statusDisplay) {
                statusDisplay.textContent = 'WebSocket接続がありません';
            }
            return;
        }
        
        const message = { action, ...data };
        ws.send(JSON.stringify(message));
        console.log('WebSocket command sent:', message);
    }

    // ========================================
    // SECTION 2: HTTP FALLBACK (Calibration)
    // ========================================
    
    function sendControlCommand(command, data = {}) {
        if (!statusDisplay) {
            console.error('statusDisplay element not found');
            return;
        }
        statusDisplay.textContent = 'Sending command...';

        let body = { action: command, ...data };

        fetch('/control', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json',
            },
            body: JSON.stringify(body)
        })
        .then(response => {
            if (!response.ok) {
                return response.json().catch(() => response.text()).then(errData => {
                    throw new Error(`HTTP error ${response.status}: ${typeof errData === 'string' ? errData : (errData.status || JSON.stringify(errData))}`);
                });
            }
            return response.json();
        })
        .then(data => {
            console.log('HTTP Success:', data);
            if (data && data.status) {
                statusDisplay.textContent = data.status;
                
                // Update state based on server response
                if (data.calibrated !== undefined) {
                    isCalibrated = data.calibrated;
                }
                if (data.motor_state !== undefined) {
                    motorState = data.motor_state;
                }
            }
        })
        .catch((error) => {
            console.error('HTTP Error:', error);
            statusDisplay.textContent = `Error: ${error.message}`;
        });
    }

    function checkSystemStatus() {
        fetch('/control', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json',
            },
            body: JSON.stringify({ action: 'status' })
        })
        .then(response => response.json())
        .then(data => {
            console.log('System status:', data);
            if (data.calibrated !== undefined) {
                isCalibrated = data.calibrated;
            }
            if (data.motor_state !== undefined) {
                motorState = data.motor_state;
            }
            if (data.status && statusDisplay) {
                const code = data.state_code ? String(data.state_code) : '';
                const conn = data.connection ? String(data.connection) : '';
                let extra = '';
                if (code && conn) extra = ` (${code}/${conn})`;
                else if (code) extra = ` (${code})`;
                else if (conn) extra = ` (${conn})`;
                statusDisplay.textContent = data.status + extra;
            }
            console.log(`Calibrated: ${isCalibrated}, Motor State: ${motorState}`);
        })
        .catch((error) => {
            console.error('Status check error:', error);
        });
    }

    // ========================================
    // SECTION 3: JOYSTICK CONTROLLER
    // ========================================
    
    // Safety check for joystick elements
    if (!joystickBase || !joystickHandle) {
        console.error('Joystick elements not found');
    }

    let isDragging = false;
    let joystickCenterX, joystickCenterY;
    let maxDisplacement = joystickBase ? (joystickBase.offsetWidth / 2 - (joystickHandle ? joystickHandle.offsetWidth / 2 : 48)) : 102;
    let lastSentTime = 0;
    const sendInterval = 50;

    // Send joystick coordinates via WebSocket
    function sendJoystickCoordinates(x, y, max_d) {
        if (!ws || ws.readyState !== WebSocket.OPEN) {
            console.warn('WebSocket not connected, cannot send joystick data');
            return;
        }
        
        let message = { 
            action: 'joystick',
            x: Math.round(x), 
            y: Math.round(y), 
            max_d: Math.round(max_d) 
        };
        
        ws.send(JSON.stringify(message));
    }

    function calculateJoystickValues(event) {
        if (!joystickHandle || !statusDisplay) return;
        
        let x, y;
        if (event.type.startsWith('touch')) {
            x = event.touches[0].clientX - joystickCenterX;
            y = event.touches[0].clientY - joystickCenterY;
        } else {
            x = event.clientX - joystickCenterX;
            y = event.clientY - joystickCenterY;
        }

        let distance = Math.sqrt(x*x + y*y);
        if (distance > maxDisplacement) {
            x = (x / distance) * maxDisplacement;
            y = (y / distance) * maxDisplacement;
        }

        joystickHandle.style.transform = `translate(${x}px, ${y}px)`;

        const currentTime = Date.now();
        if (currentTime - lastSentTime > sendInterval) {
            let normalizedX = Math.round((x / maxDisplacement) * 100);
            let normalizedY = Math.round((-y / maxDisplacement) * 100);

            // Check calibration and motor state before processing joystick input
            if (!isCalibrated) {
                statusDisplay.textContent = 'STARTボタンを押してキャリブレーションを実行してください';
                sendJoystickCoordinates(0, 0, maxDisplacement);
                lastSentTime = currentTime;
                return;
            }

            // Check motor state: if STOPPED (0), suppress zone display
            if (typeof motorState !== 'undefined' && motorState === 0) {
                statusDisplay.textContent = '停止中 (STARTボタンを押して操作を再開してください)';
                sendJoystickCoordinates(0, 0, maxDisplacement);
                lastSentTime = currentTime;
                return;
            }

            // Zone detection with deadzone and turn threshold
            const DEADZONE_THRESHOLD = 0.15;
            const TURN_THRESHOLD = 0.70;
            let angle = Math.atan2(-y, x);
            let normalizedDistance = distance / maxDisplacement;
            let statusText = '停止中';
            
            if (normalizedDistance > DEADZONE_THRESHOLD) {
                let angleDeg = angle * 180 / Math.PI;
                
                if (normalizedDistance >= TURN_THRESHOLD) {
                    // Turn zones (70%-100% radius)
                    if (angleDeg >= -15 && angleDeg <= 15) {
                        statusText = '右旋回';
                    } else if ((angleDeg >= 165 && angleDeg <= 180) || (angleDeg >= -180 && angleDeg <= -165)) {
                        statusText = '左旋回';
                    } else if (angleDeg > 15 && angleDeg < 165) {
                        statusText = '前進';
                    } else {
                        statusText = '後退';
                    }
                } else {
                    // Forward/backward zones (15%-70% radius)
                    if (angleDeg >= -90 && angleDeg < 90) {
                        statusText = '前進';
                    } else {
                        statusText = '後退';
                    }
                }
                // Indicate reduced power mode clearly in UI
                if (typeof motorState !== 'undefined' && motorState === 2) {
                    statusText = '低出力 ' + statusText;
                }
                statusDisplay.textContent = statusText;
            }

            sendJoystickCoordinates(normalizedX, normalizedY, maxDisplacement);
            lastSentTime = currentTime;
        }
    }

    function onDragStart(event) {
        if (!joystickBase || !joystickHandle) return;
        
        isDragging = true;
        const rect = joystickBase.getBoundingClientRect();
        joystickCenterX = rect.left + rect.width / 2;
        joystickCenterY = rect.top + rect.height / 2;
        maxDisplacement = joystickBase.offsetWidth / 2;

        document.addEventListener('mousemove', onDrag);
        document.addEventListener('mouseup', onDragEnd);
        document.addEventListener('touchmove', onDrag, { passive: false });
        document.addEventListener('touchend', onDragEnd);
        event.preventDefault();
    }

    function onDrag(event) {
        if (!isDragging) return;
        event.preventDefault();
        calculateJoystickValues(event);
    }

    function onDragEnd() {
        if (!isDragging || !joystickHandle || !statusDisplay) return;
        
        isDragging = false;
        joystickHandle.style.cursor = 'grab';
        joystickHandle.style.transform = 'translate(0px, 0px)';
        sendJoystickCoordinates(0, 0, maxDisplacement);
        statusDisplay.textContent = '停止中';
        document.removeEventListener('mousemove', onDrag);
        document.removeEventListener('mouseup', onDragEnd);
        document.removeEventListener('touchmove', onDrag);
        document.removeEventListener('touchend', onDragEnd);
    }

    // ========================================
    // SECTION 4: ERROR HANDLING
    // ========================================
    
    let lastErrorLogTime = 0;
    let lastErrorMessage = '';
    const ERROR_LOG_THROTTLE = 2000;

    function logToSerial(level, message, filename = '', line = 0, column = 0) {
        const now = Date.now();
        if (level === 'error' && message === lastErrorMessage && (now - lastErrorLogTime) < ERROR_LOG_THROTTLE) {
            return;
        }

        if (level === 'error') {
            lastErrorMessage = message;
            lastErrorLogTime = now;
        }

        const errorData = {
            level: level,
            message: message,
            filename: filename,
            line: line,
            column: column,
            timestamp: new Date().toISOString()
        };

        console.log(`[${level.toUpperCase()}]`, message, filename ? `at ${filename}:${line}:${column}` : '');
        
        // Optional: Send to server for logging
        // fetch('/log', { method: 'POST', body: JSON.stringify(errorData) }).catch(() => {});
    }

    window.addEventListener('error', function(event) {
        logToSerial('error', event.message, event.filename, event.lineno, event.colno);
    });

    window.addEventListener('unhandledrejection', function(event) {
        logToSerial('error', 'Unhandled Promise Rejection: ' + event.reason);
    });

    // ========================================
    // SECTION 5: BUTTON HANDLERS & INIT
    // ========================================
    
    function handleStartButton() {
        if (!isCalibrated) {
            sendControlCommand('calibrate');
        } else {
            sendWebSocketCommand('start');
        }
    }
    
    function handleStopButton() {
        sendWebSocketCommand('stop');
    }

    // === INITIALIZATION ===
    document.addEventListener('DOMContentLoaded', (event) => {
        console.log('========================================');
        console.log('Web Client Initialization Started');
        console.log('========================================');
        console.log('Unified JavaScript: WebSocket + Joystick + Error Handling');
        console.log('Current URL:', window.location.href);
        console.log('Protocol:', window.location.protocol);
        console.log('Hostname:', window.location.hostname);
        console.log('Port:', window.location.port);
        
        // Verify all required elements exist
        console.log('--- DOM Element Check ---');
        if (!startButton) {
            console.error('❌ START button not found');
        } else {
            console.log('✅ START button found');
        }
        if (!stopButton) {
            console.error('❌ STOP button not found');
        } else {
            console.log('✅ STOP button found');
        }
        if (!statusDisplay) {
            console.error('❌ Status display not found');
        } else {
            console.log('✅ Status display found');
        }
        if (!connectionOverlay) {
            console.warn('⚠️ Connection overlay not found');
        } else {
            console.log('✅ Connection overlay found');
        }
        if (!joystickBase) {
            console.error('❌ Joystick base not found');
        } else {
            console.log('✅ Joystick base found');
        }
        if (!joystickHandle) {
            console.error('❌ Joystick handle not found');
        } else {
            console.log('✅ Joystick handle found');
        }
        
        console.log('--- Setting up Event Listeners ---');
        // Setup button event listeners
        if (startButton) {
            startButton.addEventListener('click', handleStartButton);
            console.log('✅ START button listener attached');
        }
        if (stopButton) {
            stopButton.addEventListener('click', handleStopButton);
            console.log('✅ STOP button listener attached');
        }
        
        // Setup joystick event listeners
        if (joystickHandle) {
            joystickHandle.addEventListener('mousedown', onDragStart);
            joystickHandle.addEventListener('touchstart', onDragStart, { passive: false });
            console.log('✅ Joystick listeners attached');
        }
        
        console.log('--- Initiating WebSocket Connection ---');
        // Connect WebSocket
        try {
            connectWebSocket();
        } catch (error) {
            console.error('❌ CRITICAL: Failed to initiate WebSocket connection:', error);
            if (statusDisplay) {
                statusDisplay.textContent = 'WebSocket接続エラー: ' + error.message;
            }
        }
        
        console.log('========================================');
        console.log('Initialization Complete');
        console.log('========================================');
    });
)JS";

#endif // WEB_CLIENT_H
