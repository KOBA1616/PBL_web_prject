// JavaScript Core Functions - WebSocket Version
#ifndef JS_CORE_H
#define JS_CORE_H

#include <Arduino.h>

const char js_core[] PROGMEM = R"JS(
        // === CORE VARIABLES ===
        const startButton = document.getElementById('start');
        const stopButton = document.getElementById('stop');
        const statusDisplay = document.getElementById('status_display');
        let socket;

        // === WEBSOCKET FUNCTIONS ===
        function initWebSocket() {
            const gateway = `ws://${window.location.hostname}:81/`;
            socket = new WebSocket(gateway);

            socket.onopen = function(event) {
                console.log('WebSocket connection opened.');
                updateStatus('Connected');
            };

            socket.onclose = function(event) {
                console.log('WebSocket connection closed.');
                updateStatus('Disconnected. Retrying...');
                // Try to reconnect every 3 seconds
                setTimeout(initWebSocket, 3000);
            };

            socket.onmessage = function(event) {
                console.log('Received: ' + event.data);
                try {
                    const data = JSON.parse(event.data);
                    if (data.status) {
                        updateStatus(data.status);
                    }
                    if (typeof data.calibrated !== 'undefined') {
                        updateUICalibrationStatus(data.calibrated);
                    }
                } catch (e) {
                    console.error("Error parsing message JSON", e);
                }
            };

            socket.onerror = function(error) {
                console.error('WebSocket Error: ' + error);
                // onclose will be called next, which will handle reconnection.
            };
        }

        function sendControlCommand(command, data = {}) {
            if (socket && socket.readyState === WebSocket.OPEN) {
                const message = { action: command, ...data };
                socket.send(JSON.stringify(message));
            } else {
                console.log('WebSocket not open. Cannot send command.');
            }
        }

        // === UI FUNCTIONS ===
        function updateStatus(message) {
            if (statusDisplay) {
                statusDisplay.textContent = message;
            }
        }

        function updateUICalibrationStatus(calibrated) {
            const joystickBase = document.getElementById('joystick-base');
            if (!joystickBase || !startButton || !stopButton) return;

            if (calibrated) {
                joystickBase.style.opacity = 1;
                stopButton.disabled = false;
                startButton.disabled = true;
            } else {
                joystickBase.style.opacity = 0.6;
                stopButton.disabled = true;
                startButton.disabled = false;
            }
        }

        // === INITIALIZATION ===
        document.addEventListener('DOMContentLoaded', (event) => {
            initWebSocket();

            startButton.addEventListener('click', () => sendControlCommand('start'));
            stopButton.addEventListener('click', () => sendControlCommand('stop'));

            updateUICalibrationStatus(false); // Initial state
        });
)JS";

#endif // JS_CORE_H
