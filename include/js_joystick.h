// JavaScript Joystick Controller - WebSocket Version with Zone Detection
#ifndef JS_JOYSTICK_H
#define JS_JOYSTICK_H

#include <Arduino.h>

const char js_joystick[] PROGMEM = R"JS(
        // === JOYSTICK CONTROLLER ===
        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');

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
            // console.log('Joystick:', message); // Uncomment for debugging
        }

        function calculateJoystickValues(event) {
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

            // ===== PRIORITY CHECK: Display status immediately based on state =====
            // This runs on every frame to ensure immediate feedback
            if (!isCalibrated) {
                statusDisplay.textContent = 'STARTボタンを押してキャリブレーションを実行してください';
                console.log('[Frame] Status set: Calibration required (isCalibrated=' + isCalibrated + ')');
            } else if (typeof motorState !== 'undefined' && motorState === 0) {
                statusDisplay.textContent = '停止中 (STARTボタンを押して操作を再開してください)';
                console.log('[Frame] Status set: Motor stopped (motorState=' + motorState + ')');
            }
            // If calibrated and running, status will be updated below based on zone

            const currentTime = Date.now();
            if (currentTime - lastSentTime > sendInterval) {
                let normalizedX = Math.round((x / maxDisplacement) * 100);
                let normalizedY = Math.round((-y / maxDisplacement) * 100);

                // Check calibration and motor state before processing joystick input
                if (!isCalibrated) {
                    // Send zero coordinates
                    sendJoystickCoordinates(0, 0, maxDisplacement);
                    lastSentTime = currentTime;
                    return;
                }

                // Check motor state: if STOPPED (0), suppress zone display
                if (typeof motorState !== 'undefined' && motorState === 0) {
                    // Motor is STOPPED - send coordinates but don't show zone info
                    sendJoystickCoordinates(0, 0, maxDisplacement);
                    lastSentTime = currentTime;
                    return;
                }

                // Zone detection with deadzone and turn threshold
                const DEADZONE_THRESHOLD = 0.15;        // 15% deadzone
                const TURN_THRESHOLD = 0.70;            // 70% minimum distance for turns
                let angle = Math.atan2(-y, x);          // Angle in radians (Y-inverted: unit circle with -y for SVG coords, 0°=right, 90°=up, 180°=left, -90°=down)
                let normalizedDistance = distance / maxDisplacement;
                let zone = '';
                
                // Set default status text based on calibration state priority
                let statusText;
                if (!isCalibrated) {
                    statusText = 'STARTボタンを押してキャリブレーションを実行してください';
                } else if (typeof motorState !== 'undefined' && motorState === 0) {
                    statusText = '停止中 (STARTボタンを押して操作を再開してください)';
                } else {
                    statusText = '停止中'; // Only for deadzone when calibrated and running
                }
                
                if (normalizedDistance > DEADZONE_THRESHOLD) {
                    // Convert angle to degrees for easier calculation
                    let angleDeg = angle * 180 / Math.PI;
                    
                    // Determine zone based on angle and distance
                    if (normalizedDistance >= TURN_THRESHOLD) {
                        // Distance >= 70%: Turn zones enabled
                        // Turn zones: ±15° from horizontal (right=0°, left=180°)
                        if (angleDeg >= -15 && angleDeg <= 15) {
                            zone = 'right';
                            statusText = '右旋回';
                        } else if ((angleDeg >= 165 && angleDeg <= 180) || (angleDeg >= -180 && angleDeg <= -165)) {
                            zone = 'left';
                            statusText = '左旋回';
                        } else if (angleDeg > 15 && angleDeg < 165) {
                            zone = 'forward';
                            statusText = '前進';
                        } else if (angleDeg > -165 && angleDeg < -15) {
                            zone = 'backward';
                            statusText = '後退';
                        }
                    } else {
                        // Distance < 70%: Forward/backward only (no turns)
                        // Upper half-circle (0° to 180°) = forward
                        // Lower half-circle (-180° to 0°) = backward
                        if (angleDeg >= 0 && angleDeg <= 180) {
                            zone = 'forward';
                            statusText = '前進';
                        } else {
                            zone = 'backward';
                            statusText = '後退';
                        }
                    }
                }
                
                console.log('[SendInterval] Status text: ' + statusText + ' (isCalibrated=' + isCalibrated + ', motorState=' + motorState + ', zone=' + zone + ')');
                statusDisplay.textContent = statusText;

                sendJoystickCoordinates(normalizedX, normalizedY, maxDisplacement);
                lastSentTime = currentTime;
            }
        }

        function onDragStart(event) {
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
            calculateJoystickValues(event);
            event.preventDefault();
        }

        function onDragEnd() {
            if (!isDragging) return;
            console.log('[onDragEnd] Called (isCalibrated=' + isCalibrated + ', motorState=' + motorState + ')');
            isDragging = false;
            joystickHandle.style.cursor = 'grab';
            joystickHandle.style.transform = 'translate(0px, 0px)';
            sendJoystickCoordinates(0, 0, maxDisplacement);
            
            // Prioritize calibration message over stopped state
            // Note: Immediate status check in calculateJoystickValues() handles real-time display
            // This only sets status when drag ends
            if (!isCalibrated) {
                console.log('[onDragEnd] Setting status: Calibration required');
                statusDisplay.textContent = 'STARTボタンを押してキャリブレーションを実行してください';
            } else if (typeof motorState !== 'undefined' && motorState === 0) {
                console.log('[onDragEnd] Setting status: Motor stopped');
                statusDisplay.textContent = '停止中 (STARTボタンを押して操作を再開してください)';
            }
            
            console.log('[onDragEnd] Final status: ' + statusDisplay.textContent);
            
            document.removeEventListener('mousemove', onDrag);
            document.removeEventListener('mouseup', onDragEnd);
            document.removeEventListener('touchmove', onDrag);
            document.removeEventListener('touchend', onDragEnd);
        }

        // Add event listeners only if elements exist
        if (joystickHandle) {
            joystickHandle.addEventListener('mousedown', onDragStart);
            joystickHandle.addEventListener('touchstart', onDragStart, { passive: false });
        } else {
            console.error('Cannot attach joystick listeners - joystickHandle not found');
        }
)JS";

#endif // JS_JOYSTICK_H
