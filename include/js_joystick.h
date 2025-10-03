// JavaScript Joystick Controller - HTTP POST Version with Zone Detection
#ifndef JS_JOYSTICK_H
#define JS_JOYSTICK_H

#include <Arduino.h>

const char js_joystick[] PROGMEM = R"JS(
        // === JOYSTICK CONTROLLER ===
        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');

        let isDragging = false;
        let joystickCenterX, joystickCenterY;
        let maxDisplacement = joystickBase.offsetWidth / 2 - joystickHandle.offsetWidth / 2;
        let lastSentTime = 0;
        const sendInterval = 50;

        // Send joystick coordinates via HTTP POST
        function sendJoystickCoordinates(x, y, zone = '') {
            let body = { x: Math.round(x), y: Math.round(y), zone: zone };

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
                        throw new Error(`HTTP error ${response.status}`);
                    });
                }
                return response.json();
            })
            .then(data => {
                console.log(`Joystick: x=${x}, y=${y}, zone=${zone}`);
            })
            .catch((error) => {
                console.error('Joystick Error:', error);
            });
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

            const currentTime = Date.now();
            if (currentTime - lastSentTime > sendInterval) {
                let normalizedX = Math.round((x / maxDisplacement) * 100);
                let normalizedY = Math.round((-y / maxDisplacement) * 100);

                // Check calibration status before processing joystick input
                if (!isCalibrated) {
                    statusDisplay.textContent = 'STARTボタンを押してキャリブレーションを実行してください';
                    // Still send coordinates but don't show zone info
                    sendJoystickCoordinates(0, 0, '');
                    lastSentTime = currentTime;
                    return;
                }

                // Zone detection with deadzone and turn threshold
                const DEADZONE_THRESHOLD = 0.15;        // 15% deadzone
                const TURN_THRESHOLD = 0.70;            // 70% minimum distance for turns
                let angle = Math.atan2(-y, x);          // Angle in radians
                let normalizedDistance = distance / maxDisplacement;
                let zone = '';
                let statusText = '停止中';
                
                if (normalizedDistance > DEADZONE_THRESHOLD) {
                    // Convert angle to degrees for easier calculation
                    let angleDeg = angle * 180 / Math.PI;
                    
                    // Determine zone based on angle and distance
                    // Turn zones: ±15° from horizontal (left/right) AND distance >= 70%
                    if (normalizedDistance >= TURN_THRESHOLD) {
                        if (angleDeg >= -15 && angleDeg < 15) {
                            zone = 'right';
                            statusText = '右旋回';
                        } else if (angleDeg >= 165 || angleDeg < -165) {
                            zone = 'left';
                            statusText = '左旋回';
                        } else if (angleDeg >= 15 && angleDeg < 165) {
                            zone = 'forward';
                            statusText = '前進';
                        } else if (angleDeg >= -165 && angleDeg < -15) {
                            zone = 'backward';
                            statusText = '後退';
                        }
                    } else {
                        // Distance < 70%: only forward/backward
                        if (angleDeg >= -90 && angleDeg < 90) {
                            if (angleDeg >= -15 && angleDeg < 15) {
                                // Too close to horizontal but < 70%, treat as forward
                                zone = 'forward';
                                statusText = '前進';
                            } else {
                                zone = 'forward';
                                statusText = '前進';
                            }
                        } else {
                            if (angleDeg >= 165 || angleDeg < -165) {
                                // Too close to horizontal but < 70%, treat as backward
                                zone = 'backward';
                                statusText = '後退';
                            } else {
                                zone = 'backward';
                                statusText = '後退';
                            }
                        }
                    }
                    statusDisplay.textContent = statusText;
                }

                sendJoystickCoordinates(normalizedX, normalizedY, zone);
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
            isDragging = false;
            joystickHandle.style.cursor = 'grab';
            joystickHandle.style.transform = 'translate(0px, 0px)';
            sendJoystickCoordinates(0, 0, '');
            statusDisplay.textContent = '停止中';
            document.removeEventListener('mousemove', onDrag);
            document.removeEventListener('mouseup', onDragEnd);
            document.removeEventListener('touchmove', onDrag);
            document.removeEventListener('touchend', onDragEnd);
        }

        joystickHandle.addEventListener('mousedown', onDragStart);
        joystickHandle.addEventListener('touchstart', onDragStart, { passive: false });
)JS";

#endif // JS_JOYSTICK_H
