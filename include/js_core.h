// JavaScript Core Functions - WebSocket Version with Overlay and Heartbeat
#ifndef JS_CORE_H
#define JS_CORE_H

#include <Arduino.h>

const char js_core[] PROGMEM = R"JS(
        // === CORE VARIABLES ===
        const startButton = document.getElementById('start');
        const stopButton = document.getElementById('stop');
        const statusDisplay = document.getElementById('status_display');
        const connectionOverlay = document.getElementById('connection-overlay');
        const connectionStatusText = document.getElementById('connection-status-text');
        let socket;

        // === UI FUNCTIONS ===
        function showConnectionOverlay(message) {
            if (connectionStatusText) connectionStatusText.innerHTML = message;
            if (connectionOverlay) connectionOverlay.classList.remove('hidden');
        }

        function hideConnectionOverlay() {
            if (connectionOverlay) connectionOverlay.classList.add('hidden');
        }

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

        // === WEBSOCKET FUNCTIONS ===
        function initWebSocket() {
            showConnectionOverlay('Connecting to server...');
            const gateway = `ws://${window.location.hostname}:81/`;
            socket = new WebSocket(gateway);

            socket.onopen = function(event) {
                console.log('WebSocket connection opened.');
                hideConnectionOverlay();
                updateStatus('Connected');
            };

            socket.onclose = function(event) {
                console.log('WebSocket connection closed.');
                showConnectionOverlay('Connection Lost.<br>Retrying in 3 seconds...');
                updateUICalibrationStatus(false); // Revert to safe state
                setTimeout(initWebSocket, 3000);
            };

            socket.onmessage = function(event) {
                // Don't log pings to avoid console spam
                if (!event.data.includes('ping')) {
                    console.log('Received: ' + event.data);
                }

                try {
                    const data = JSON.parse(event.data);

                    // Handle ping requests from server
                    if (data.action === 'ping') {
                        sendControlCommand('pong');
                        return;
                    }

                    if (data.status) {
                        updateStatus(data.status);
                    }
                    if (data.error) {
                        // Display server-sent errors, e.g. "device busy"
                        updateStatus('Error: ' + data.error);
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

        // === INITIALIZATION ===
        document.addEventListener('DOMContentLoaded', (event) => {
            hideConnectionOverlay();
            initWebSocket();

            startButton.addEventListener('click', () => sendControlCommand('start'));
            stopButton.addEventListener('click', () => sendControlCommand('stop'));

            updateUICalibrationStatus(false);
        });
)JS";

#endif // JS_CORE_H
