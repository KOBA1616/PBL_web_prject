// JavaScript Core Functions - Refactored for new UI logic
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
        let isMotorRunning = false;

        // === UI FUNCTIONS ===
        function showOverlay(message) {
            if (!connectionOverlay || !connectionStatusText) return;
            connectionStatusText.textContent = message;
            connectionOverlay.classList.remove('hidden');
        }

        function hideOverlay() {
            if (!connectionOverlay) return;
            connectionOverlay.classList.add('hidden');
        }

        function updateStatus(message, isError = false) {
            if (statusDisplay) {
                statusDisplay.textContent = message;
                statusDisplay.style.color = isError ? '#D32F2F' : '#000000';
                // Set background color for error/important status, otherwise use default
                statusDisplay.style.backgroundColor = isError ? '#ffdddd' : '#e0e0e0';
            }
        }

        function updateUIMotorState(state, calibrated) {
            const joystickBase = document.getElementById('joystick-base');
            if (!joystickBase || !startButton || !stopButton) return;

            const isEmergencyStop = (state === 3);
            const isRunning = (state === 1 || state === 2); // RUNNING or REDUCED_POWER
            isMotorRunning = isRunning; // Update global flag

            // Set background to red only for the latched emergency stop state
            document.body.style.backgroundColor = isEmergencyStop ? '#ffdddd' : '#f0f0f0';

            // Joystick is usable only when calibrated and running
            joystickBase.style.opacity = (calibrated && isRunning) ? 1.0 : 0.6;

            // STOP button is enabled only when running
            stopButton.disabled = !isRunning;

            // START button is disabled only when running
            startButton.disabled = isRunning;
        }

        // === WEBSOCKET FUNCTIONS ===
        function initWebSocket() {
            showOverlay('Connecting to server...');
            const gateway = `ws://${window.location.hostname}:81/`;
            socket = new WebSocket(gateway);

            socket.onopen = function(event) {
                console.log('WebSocket connection opened.');
                hideOverlay();
                updateStatus('Press START'); // Simplified initial message
            };

            socket.onclose = function(event) {
                console.log('WebSocket connection closed.');
                showOverlay('Connection Lost. Retrying...');
                updateUIMotorState(-1, false); // Revert to a safe, non-operational state
                setTimeout(initWebSocket, 3000);
            };

            socket.onmessage = function(event) {
                if (!event.data.includes('ping')) {
                    console.log('Received: ' + event.data);
                }

                try {
                    const data = JSON.parse(event.data);

                    if (data.action === 'ping') {
                        sendControlCommand('pong');
                        return;
                    }

                    if (data.status) {
                        updateStatus(data.status, (data.error || (data.motor_state === 3)));
                    }
                    if (data.error) {
                        console.error('Server error:', data.error);
                    }

                    // Always update UI state from server message
                    if (typeof data.motor_state !== 'undefined' && typeof data.calibrated !== 'undefined') {
                        updateUIMotorState(data.motor_state, data.calibrated);
                    }
                } catch (e) {
                    console.error("Error parsing message JSON", e);
                }
            };

            socket.onerror = function(error) {
                console.error('WebSocket Error:', error);
                updateStatus('WebSocket connection error.', true);
            };
        }

        function sendControlCommand(command, data = {}) {
            if (socket && socket.readyState === WebSocket.OPEN) {
                const message = { action: command, ...data };
                socket.send(JSON.stringify(message));
            } else {
                console.log('WebSocket not open. Cannot send command.');
                updateStatus('Not connected. Cannot send command.', true);
            }
        }

        // === INITIALIZATION ===
        document.addEventListener('DOMContentLoaded', (event) => {
            initWebSocket();

            startButton.addEventListener('click', () => sendControlCommand('start'));
            stopButton.addEventListener('click', () => sendControlCommand('stop'));

            // Set a safe initial state before connection is established
            updateUIMotorState(-1, false);
            updateStatus('Press START');
        });
)JS";

#endif // JS_CORE_H
