// JavaScript Core Functions - WebSocket Version
#ifndef JS_CORE_H
#define JS_CORE_H

#include <Arduino.h>

const char js_core[] PROGMEM = R"JS(
        // === CORE VARIABLES (WEBSOCKET VERSION) ===
        const startButton = document.getElementById('start');
        const stopButton = document.getElementById('stop');
        const statusDisplay = document.getElementById('status_display');
        const connectionOverlay = document.getElementById('connection-overlay');
        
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
        const PING_INTERVAL_MS = 5000;

        // === WEBSOCKET CONNECTION ===
        function connectWebSocket() {
            const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:';
            const wsUrl = protocol + '//' + window.location.hostname + ':81/';
            
            console.log('Connecting to WebSocket:', wsUrl);
            
            try {
                ws = new WebSocket(wsUrl);
            } catch (error) {
                console.error('Failed to create WebSocket:', error);
                if (connectionOverlay) {
                    connectionOverlay.classList.remove('hidden');
                }
                if (statusDisplay) {
                    statusDisplay.textContent = 'WebSocket接続エラー: ' + error.message;
                }
                return;
            }
            
            ws.onopen = function() {
                console.log('WebSocket connected');
                wsReconnectAttempts = 0;
                if (connectionOverlay) {
                    connectionOverlay.classList.add('hidden');
                }
                // Initial message will be updated by checkSystemStatus()
                if (statusDisplay) {
                    statusDisplay.textContent = 'サーバーに接続中...';
                }
                
                // Start ping/pong heartbeat
                if (pingInterval) clearInterval(pingInterval);
                pingInterval = setInterval(() => {
                    if (ws && ws.readyState === WebSocket.OPEN) {
                        ws.send(JSON.stringify({ action: 'ping' }));
                        console.log('PING sent');
                    }
                }, PING_INTERVAL_MS);
                
                // Check system status on connection (will update status display)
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
                        statusDisplay.textContent = data.status;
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
                console.error('WebSocket error:', error);
                if (statusDisplay) {
                    statusDisplay.textContent = 'WebSocket接続エラー';
                }
            };
            
            ws.onclose = function() {
                console.log('WebSocket disconnected');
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
                        statusDisplay.textContent = `再接続中... (${wsReconnectAttempts}/${MAX_WS_RECONNECT_ATTEMPTS})`;
                    }
                    
                    setTimeout(() => {
                        console.log(`Reconnection attempt ${wsReconnectAttempts}/${MAX_WS_RECONNECT_ATTEMPTS}`);
                        connectWebSocket();
                    }, WS_RECONNECT_DELAY_MS);
                } else {
                    if (connectionOverlay) {
                        connectionOverlay.classList.remove('hidden');
                    }
                    if (statusDisplay) {
                        statusDisplay.textContent = '接続が失われました。ページを更新してください。';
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

        // === FALLBACK HTTP COMMAND (for calibration only) ===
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

        // === STATUS CHECK FUNCTION ===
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
                
                // Update status display based on state priority
                if (data.status) {
                    statusDisplay.textContent = data.status;
                } else {
                    // Set default message based on calibration and motor state
                    if (!isCalibrated) {
                        statusDisplay.textContent = 'STARTボタンを押してキャリブレーションを実行してください';
                    } else if (motorState === 0) {
                        statusDisplay.textContent = '停止中 (STARTボタンを押して操作を再開してください)';
                    } else {
                        statusDisplay.textContent = 'サーバーに接続しました';
                    }
                }
                
                console.log(`Calibrated: ${isCalibrated}, Motor State: ${motorState}`);
            })
            .catch((error) => {
                console.error('Status check error:', error);
            });
        }

        // === BUTTON HANDLERS ===
        function handleStartButton() {
            if (!isCalibrated) {
                // Use HTTP for calibration
                sendControlCommand('calibrate');
            } else {
                // Use WebSocket for START
                sendWebSocketCommand('start');
            }
        }
        
        function handleStopButton() {
            // Use WebSocket for STOP
            sendWebSocketCommand('stop');
        }

        // === INITIALIZATION ===
        document.addEventListener('DOMContentLoaded', (event) => {
            console.log('Joystick control initialized (WebSocket version)');
            
            // Verify all required elements exist
            if (!startButton) {
                console.error('START button not found');
            }
            if (!stopButton) {
                console.error('STOP button not found');
            }
            if (!statusDisplay) {
                console.error('Status display not found');
            }
            if (!connectionOverlay) {
                console.warn('Connection overlay not found - will skip overlay control');
            }
            
            // Setup button event listeners
            if (startButton) {
                startButton.addEventListener('click', handleStartButton);
            }
            if (stopButton) {
                stopButton.addEventListener('click', handleStopButton);
            }
            
            // Connect WebSocket
            try {
                connectWebSocket();
            } catch (error) {
                console.error('Failed to connect WebSocket:', error);
                if (statusDisplay) {
                    statusDisplay.textContent = 'WebSocket接続エラー: ' + error.message;
                }
            }
        });
)JS";

#endif // JS_CORE_H
