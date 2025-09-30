// JavaScript Joystick Controller - ジョイスティック制御専用
#ifndef JS_JOYSTICK_H
#define JS_JOYSTICK_H

#include <Arduino.h>

const char js_joystick[] PROGMEM = R"JS(
        // === JOYSTICK CONTROLLER ===
        let joystickState = {
            isDragging: false,
            centerX: 0,
            centerY: 0,
            maxDisplacement: 0,
            lastSentTime: 0,
            animationFrameId: null,
            lastX: 0,
            lastY: 0
        };
        const JOYSTICK_COMMAND_INTERVAL = 100; // 100ms throttle for sending commands

        function initializeJoystick() {
            return new Promise((resolve, reject) => {
                if (!joystickBase || !joystickHandle) {
                    return reject(new Error('Joystick elements not found'));
                }

                try {
                    const rect = joystickBase.getBoundingClientRect();
                    if (rect.width === 0 || rect.height === 0) {
                       console.warn("Joystick dimensions are zero. Deferring initialization.");
                       // It's possible the element is not yet rendered.
                       // Let's wait for the next frame.
                       requestAnimationFrame(() => {
                           initializeJoystick().then(resolve).catch(reject);
                       });
                       return;
                    }

                    joystickState.centerX = rect.left + rect.width / 2;
                    joystickState.centerY = rect.top + rect.height / 2;
                    joystickState.maxDisplacement = (joystickBase.offsetWidth / 2) - (joystickHandle.offsetWidth / 2);

                    logDebugData('info', `Joystick initialized: center=(${joystickState.centerX.toFixed(2)}, ${joystickState.centerY.toFixed(2)}), max_d=${joystickState.maxDisplacement.toFixed(2)}`);

                    setupJoystickEventListeners();
                    resolve(true);

                } catch (error) {
                    handleComponentError('JoystickInit', error);
                    reject(error);
                }
            });
        }

        function setupJoystickEventListeners() {
            joystickHandle.addEventListener('mousedown', onDragStart);
            document.addEventListener('mousemove', onDrag);
            document.addEventListener('mouseup', onDragEnd);

            joystickHandle.addEventListener('touchstart', onDragStart, { passive: false });
            document.addEventListener('touchmove', onDrag, { passive: false });
            document.addEventListener('touchend', onDragEnd);
        }

        function onDragStart(event) {
            if (!isSystemReady) return;
            event.preventDefault();
            joystickState.isDragging = true;
            joystickHandle.style.cursor = 'grabbing';

            if (joystickState.animationFrameId) {
                cancelAnimationFrame(joystickState.animationFrameId);
            }
            joystickState.animationFrameId = requestAnimationFrame(joystickUpdateLoop);
        }

        function onDrag(event) {
            if (!joystickState.isDragging) return;
            event.preventDefault();

            let clientX, clientY;
            if (event.type.startsWith('touch')) {
                clientX = event.touches[0].clientX;
                clientY = event.touches[0].clientY;
            } else {
                clientX = event.clientX;
                clientY = event.clientY;
            }
            handleMove(clientX, clientY);
        }

        function onDragEnd() {
            if (!joystickState.isDragging) return;
            joystickState.isDragging = false;
            joystickHandle.style.cursor = 'grab';
            joystickHandle.style.transform = 'translate(0px, 0px)';
            
            if (joystickState.animationFrameId) {
                cancelAnimationFrame(joystickState.animationFrameId);
                joystickState.animationFrameId = null;
            }
            
            // Send a final stop command
            if (joystickState.lastX !== 0 || joystickState.lastY !== 0) {
                sendControlCommand('joystick', { x: 0, y: 0, max_d: joystickState.maxDisplacement });
                joystickState.lastX = 0;
                joystickState.lastY = 0;
            }
        }

        function handleMove(clientX, clientY) {
            let rawX = clientX - joystickState.centerX;
            let rawY = clientY - joystickState.centerY;

            let angle = Math.atan2(rawY, rawX);
            let distance = Math.min(Math.sqrt(rawX*rawX + rawY*rawY), joystickState.maxDisplacement);

            let handleX = distance * Math.cos(angle);
            let handleY = distance * Math.sin(angle);
            
            joystickState.lastX = handleX;
            joystickState.lastY = handleY;

            joystickHandle.style.transform = `translate(${handleX}px, ${handleY}px)`;
        }

        function joystickUpdateLoop() {
            if (!joystickState.isDragging) {
                joystickState.animationFrameId = null;
                return;
            }

            const now = Date.now();
            if (now - joystickState.lastSentTime > JOYSTICK_COMMAND_INTERVAL) {
                const data = {
                    x: joystickState.lastX,
                    y: joystickState.lastY,
                    max_d: joystickState.maxDisplacement
                };
                sendControlCommand('joystick', data);
                joystickState.lastSentTime = now;
            }

            joystickState.animationFrameId = requestAnimationFrame(joystickUpdateLoop);
        }
)JS";

#endif // JS_JOYSTICK_H