// JavaScript Core Functions - 基本機能
#ifndef JS_CORE_H
#define JS_CORE_H

#include <Arduino.h>

const char js_core[] PROGMEM = R"JS(
        // === CORE VARIABLES ===
        let isDeviceBusy = false;
        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');
        const startButton = document.getElementById('start');
        const stopButton = document.getElementById('stop');
        const statusDisplay = document.getElementById('status_display');
        const connectionOverlay = document.getElementById('connection-overlay');
        const connectionStatusText = document.getElementById('connection-status-text');

        let isSystemReady = false;
        let isJoystickEnabled = false;
        let seenObjects = new Set();

        let lastStatusUpdate = 0;
        let lastStatusMessage = '';
        const STATUS_UPDATE_THROTTLE = 500;

        // Verify elements exist
        if (!joystickBase) console.error('joystick-base element not found');
        if (!joystickHandle) console.error('joystick-handle element not found');
        if (!startButton) console.error('start button element not found');
        if (!stopButton) console.error('stop button element not found');
        if (!statusDisplay) console.error('status_display element not found');
        if (!connectionOverlay) console.error('connection-overlay element not found');
        if (!connectionStatusText) console.error('connection-status-text element not found');

        // === CORE FUNCTIONS ===
        function showConnectionOverlay(message) {
            if(connectionStatusText) connectionStatusText.innerHTML = message;
            if(connectionOverlay) connectionOverlay.classList.remove('hidden');
        }

        function hideConnectionOverlay() {
            if(connectionOverlay) connectionOverlay.classList.add('hidden');
        }

        function updateStatus(message) {
            const now = Date.now();
            if (now - lastStatusUpdate < STATUS_UPDATE_THROTTLE && message === lastStatusMessage) {
                return;
            }
            if (statusDisplay) {
                statusDisplay.textContent = message;
                const msgLower = message.toLowerCase();
                if (msgLower.includes('error') || msgLower.includes('timeout') || msgLower.includes('failed') || msgLower.includes('warning') || msgLower.includes('device_busy') || msgLower.includes('connection failed')) {
                    statusDisplay.style.backgroundColor = '#e74c3c'; // Red
                    statusDisplay.style.color = '#fff';
                } else if (msgLower.includes('connecting') || msgLower.includes('connection') || msgLower.includes('restored') || msgLower.includes('offline') || msgLower.includes('retrying')) {
                    statusDisplay.style.backgroundColor = '#3498db'; // Blue
                    statusDisplay.style.color = '#fff';
                } else if (msgLower.includes('ready') || msgLower.includes('calibrat') || msgLower.includes('system') || msgLower.includes('start') || msgLower.includes('standby') || msgLower.includes('enable') || msgLower.includes('connected')) {
                    statusDisplay.style.backgroundColor = '#2ecc71'; // Green
                    statusDisplay.style.color = '#fff';
                } else if (msgLower.includes('sending') || msgLower.includes('command') || msgLower.includes('sent') || msgLower.includes('stop') || msgLower.includes('motor')) {
                    statusDisplay.style.backgroundColor = '#95a5a6'; // Gray
                    statusDisplay.style.color = '#fff';
                } else {
                    statusDisplay.style.backgroundColor = '#ecf0f1'; // Light Gray
                    statusDisplay.style.color = '#333';
                }
            }
            lastStatusUpdate = now;
            lastStatusMessage = message;
        }

        let connectionState = {
            isOnline: true,
            lastSuccessTime: Date.now(),
            retryCount: 0,
            maxRetries: 5,
            baseTimeout: 5000,
            maxTimeout: 20000,
            isRetrying: false
        };
        
        let commandQueue = [];
        
        function sendControlCommand(command, data = {}, retryAttempt = 0) {
            try {
                if (connectionState.isRetrying && retryAttempt === 0 && command !== 'ping') {
                    console.log(`Command '${command}' queued during retry.`);
                    queueCommand(command, data);
                    return;
                }

                if (command === 'joystick' && !isJoystickEnabled) {
                    return;
                }
                
                if (retryAttempt === 0 && command !== 'ping' && command !== 'joystick') {
                    logDebugData('info', `Sending command: ${command}`);
                }
                
                let body = { action: command, ...data };
                
                const controller = new AbortController();
                const timeoutId = setTimeout(() => controller.abort(), connectionState.baseTimeout);

                fetch('/control', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json; charset=utf-8' },
                    body: JSON.stringify(body),
                    signal: controller.signal
                }).then(response => {
                    clearTimeout(timeoutId);
                    if (!response.ok) {
                        return response.json().catch(() => response.text()).then(errData => {
                            const errorMsg = typeof errData === 'string' ? errData : (errData.status || JSON.stringify(errData));
                            throw new Error(`HTTP ${response.status}: ${errorMsg}`);
                        });
                    }
                    return response.json();
                })
                .then(data => {
                    hideConnectionOverlay();
                    connectionState.isRetrying = false;
                    connectionState.isOnline = true;
                    connectionState.lastSuccessTime = Date.now();
                    connectionState.retryCount = 0;
                    
                    processCommandQueue();
                    
                    if (!data) {
                        updateStatus('Warning: Empty server response');
                        return;
                    }
                    
                    if (data.device_busy) {
                        updateStatus(data.status || 'Device is busy. Control locked.');
                        disableAllControls();
                        isDeviceBusy = true;
                        return;
                    }
                    
                    if (isDeviceBusy && !data.device_busy) {
                        updateStatus('Control available. Reloading...');
                        setTimeout(() => location.reload(), 1500);
                        return;
                    }
                    isDeviceBusy = false;

                    if (data.status && data.status !== 'ping_ok' && command !== 'joystick') {
                        updateStatus(data.status);
                    }
                    
                    const isCalibrated = data.calibrated || false;
                    const motorsEnabled = data.motors_enabled || false;
                    const stopState = data.stop_state || false;

                    if (stopState) {
                        updateUICalibrationStatus(false, false);
                    } else {
                        updateUICalibrationStatus(isCalibrated, motorsEnabled);
                    }

                }).catch((error) => {
                    clearTimeout(timeoutId);
                    connectionState.retryCount++;
                    
                    if (retryAttempt < connectionState.maxRetries) {
                        connectionState.isRetrying = true;
                        const retryDelay = Math.min(1000 * Math.pow(2, retryAttempt), 8000);
                        const msg = `Connection lost. Retrying in ${Math.round(retryDelay/1000)}s...`;
                        showConnectionOverlay(msg);
                        updateStatus('Connection lost. Retrying...');
                        
                        setTimeout(() => sendControlCommand(command, data, retryAttempt + 1), retryDelay);
                        return;
                    }
                    
                    connectionState.isRetrying = false;
                    connectionState.isOnline = false;
                    handleComponentError('Network', error, {command});
                    
                    showConnectionOverlay('Server connection failed. Check Wi-Fi and reload.');
                    updateStatus('Connection Failed. Please refresh.');
                    updateUICalibrationStatus(false, false);
                });
            } catch (error) {
                handleComponentError('SendCommand', error, {command});
            }
        }
        
        function queueCommand(command, data) {
            if (command === 'joystick') return;
            commandQueue.push({command, data});
            if (commandQueue.length > 10) commandQueue.shift();
        }
        
        function processCommandQueue() {
            if (commandQueue.length === 0) return;
            const commands = [...commandQueue];
            commandQueue = [];
            commands.forEach((item, index) => {
                setTimeout(() => sendControlCommand(item.command, item.data), index * 200);
            });
        }
        
        function setupButtonEventListeners() {
            if (startButton) {
                startButton.addEventListener('click', (event) => {
                    event.preventDefault();
                    sendControlCommand('start');
                });
            }
            if (stopButton) {
                stopButton.addEventListener('click', (event) => {
                    event.preventDefault();
                    sendControlCommand('stop');
                });
            }
        }

        function startSystemMonitoring() {
            window.addEventListener('online', () => {
                updateStatus('Connection restored.');
                connectionState.isOnline = true;
                processCommandQueue();
            });
            
            window.addEventListener('offline', () => {
                updateStatus('Network offline.');
                connectionState.isOnline = false;
            });

            let connectionAttempts = 0;
            const initialPoll = setInterval(() => {
                connectionAttempts++;
                testServerConnection();

                if (isSystemReady) {
                    clearInterval(initialPoll);
                    console.log('Server connection established.');
                    updateStatus('Connected. System Ready.');
                    setInterval(testServerConnection, 10000); // Keep-alive ping
                } else if (connectionAttempts > 8) {
                    clearInterval(initialPoll);
                    console.error('Failed to connect to server.');
                    updateStatus('Connection Failed. Please refresh.');
                    if(startButton) startButton.disabled = true;
                }
            }, 1200);
        }

        function updateUICalibrationStatus(calibrated, motorsEnabled) {
            isSystemReady = calibrated && motorsEnabled;
            isJoystickEnabled = isSystemReady;

            if (joystickBase) joystickBase.style.opacity = isSystemReady ? 1 : 0.6;
            if (stopButton) stopButton.disabled = !isSystemReady;
            if (startButton) startButton.disabled = isSystemReady;

            if (!isSystemReady) {
                clearJoystickQueue();
            }
        }
        
        function testServerConnection() {
            sendControlCommand('ping');
        }

        function disableAllControls() {
            updateUICalibrationStatus(false, false);
            if (joystickBase) joystickBase.style.pointerEvents = 'none';
            if (startButton) startButton.disabled = true;
            if (stopButton) stopButton.disabled = true;
        }
        
        function enableAllControls() {
             if (joystickBase) joystickBase.style.pointerEvents = 'auto';
        }
        
        function clearJoystickQueue() {
            commandQueue = commandQueue.filter(item => item.command !== 'joystick');
        }
        
        function logDebugData(level, message, data = null) {
            console.log(`[${level}] ${message}`, data || "");
        }
)JS";

#endif // JS_CORE_H