// JavaScript Core Functions - Refactored for new UI logic
#ifndef JS_CORE_H
#define JS_CORE_H

#include <Arduino.h>

const char js_core[] PROGMEM = R"JS(
        // === CORE VARIABLES (HTTP POST VERSION) ===
        const startButton = document.getElementById('start');
        const stopButton = document.getElementById('stop');
        const statusDisplay = document.getElementById('status_display');
        
        // State tracking
        let isCalibrated = false;
        let motorState = 0; // 0=STOPPED, 1=RUNNING, 2=REDUCED_POWER, 3=EMERGENCY_STOP

        // === CONTROL COMMAND FUNCTION (HTTP POST) ===
        function sendControlCommand(command, data = {}) {
            const statusDisplay = document.getElementById('status_display');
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
                console.log('Success:', data);
                if (!data) {
                    statusDisplay.textContent = 'Warning: Server returned empty response';
                    return;
                }

                if (data.status) {
                    statusDisplay.textContent = data.status;
                    
                    // Update state based on server response
                    if (data.calibrated !== undefined) {
                        isCalibrated = data.calibrated;
                    }
                    if (data.motor_state !== undefined) {
                        motorState = data.motor_state;
                    }
                    
                    // Also detect calibration completion from status message
                    if (data.status.includes('キャリブレーション完了') || 
                        data.status.includes('操作可能')) {
                        isCalibrated = true;
                        motorState = 1; // RUNNING
                    }
                    // Detect motor resumption
                    if (data.status.includes('操作を再開')) {
                        motorState = 1; // RUNNING
                    }
                    // Detect motor stop
                    if (data.status.includes('モーターは停止') || 
                        data.status.includes('停止しました')) {
                        motorState = 0; // STOPPED
                    }
                } else {
                    statusDisplay.textContent = 'Command sent, no specific status.';
                }
            })
            .catch((error) => {
                console.error('Error:', error);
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
                if (data.status) {
                    statusDisplay.textContent = data.status;
                } else if (isCalibrated) {
                    statusDisplay.textContent = '操作可能です。STARTを押して開始してください。';
                } else {
                    statusDisplay.textContent = 'STARTを押してキャリブレーションを実行してください。';
                }
                console.log(`Calibrated: ${isCalibrated}, Motor State: ${motorState}`);
            })
            .catch((error) => {
                console.error('Status check error:', error);
                statusDisplay.textContent = 'Ready. Press START to begin.';
            });
        }

        // === INITIALIZATION ===
        document.addEventListener('DOMContentLoaded', (event) => {
            console.log('Joystick control initialized');
            
            // Hide connection overlay on page load
            const connectionOverlay = document.getElementById('connection-overlay');
            if (connectionOverlay) {
                connectionOverlay.classList.add('hidden');
            }
            
            // Setup button event listeners
            if (startButton) {
                startButton.addEventListener('click', () => sendControlCommand('start'));
            }
            if (stopButton) {
                stopButton.addEventListener('click', () => sendControlCommand('stop'));
            }
            
            // Check system status on page load
            checkSystemStatus();
        });
)JS";

#endif // JS_CORE_H
