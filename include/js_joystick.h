// JavaScript Joystick Controller - WebSocket Version
#ifndef JS_JOYSTICK_H
#define JS_JOYSTICK_H

#include <Arduino.h>

const char js_joystick[] PROGMEM = R"JS(
        // === JOYSTICK CONTROLLER ===
        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');
        const joystickStatus = document.getElementById('joystick-status');
        const svgForward = document.getElementById('joystick-forward');
        const svgBackward = document.getElementById('joystick-backward');
        const svgLeft = document.getElementById('joystick-left');
        const svgRight = document.getElementById('joystick-right');

        let isDragging = false;
        let joystickCenterX, joystickCenterY;
        let maxDisplacement = 0;
        let lastSendTime = 0;
        const sendInterval = 50; // Send data every 50ms (20 Hz)

        function calculateAndSendJoystickValues(event) {
            if (!isDragging) return;

            let clientX, clientY;
            if (event.type.startsWith('touch')) {
                clientX = event.touches[0].clientX;
                clientY = event.touches[0].clientY;
            } else {
                clientX = event.clientX;
                clientY = event.clientY;
            }

            let rawX = clientX - joystickCenterX;
            let rawY = clientY - joystickCenterY;

            let distance = Math.sqrt(rawX*rawX + rawY*rawY);
            let angle = Math.atan2(rawY, rawX);

            if (distance > maxDisplacement) {
                distance = maxDisplacement;
            }

            let handleX = distance * Math.cos(angle);
            let handleY = distance * Math.sin(angle);

            joystickHandle.style.transform = `translate(${handleX}px, ${handleY}px)`;

            // --- SVG Color-coding and Status Update ---
            const normalizedY = handleY / maxDisplacement; // -1 (top) to 1 (bottom)
            const normalizedX = handleX / maxDisplacement; // -1 (left) to 1 (right)
            const deadZone = 0.25;

            // Reset all fills
            svgForward.setAttribute('fill', 'transparent');
            svgBackward.setAttribute('fill', 'transparent');
            svgLeft.setAttribute('fill', 'transparent');
            svgRight.setAttribute('fill', 'transparent');

            let statusText = "停止中";

            if (normalizedY < -deadZone && Math.abs(normalizedX) < 0.7) {
                svgForward.setAttribute('fill', '#90ee90'); // Forward: Light Green
                statusText = "前進";
            } else if (normalizedY > deadZone && Math.abs(normalizedX) < 0.7) {
                svgBackward.setAttribute('fill', '#ffb6c1'); // Backward: Light Pink
                statusText = "後退";
            } else if (normalizedX < -deadZone && Math.abs(normalizedY) < 0.7) {
                svgLeft.setAttribute('fill', '#add8e6'); // Left: Light Blue
                statusText = "左旋回";
            } else if (normalizedX > deadZone && Math.abs(normalizedY) < 0.7) {
                svgRight.setAttribute('fill', '#add8e6'); // Right: Light Blue
                statusText = "右旋回";
            }
            joystickStatus.textContent = statusText;
            // --- End of color-coding ---

            const now = Date.now();
            if (now - lastSendTime > sendInterval) {
                sendControlCommand('joystick', { x: handleX, y: handleY, max_d: maxDisplacement });
                lastSendTime = now;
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
            calculateAndSendJoystickValues(event);
            event.preventDefault();
        }

        function onDragEnd() {
            if (!isDragging) return;
            isDragging = false;
            joystickHandle.style.transform = 'translate(0px, 0px)';

            // Reset SVG and status text
            svgForward.setAttribute('fill', 'transparent');
            svgBackward.setAttribute('fill', 'transparent');
            svgLeft.setAttribute('fill', 'transparent');
            svgRight.setAttribute('fill', 'transparent');
            joystickStatus.textContent = "停止中";

            sendControlCommand('joystick', { x: 0, y: 0, max_d: maxDisplacement });

            document.removeEventListener('mousemove', onDrag);
            document.removeEventListener('mouseup', onDragEnd);
            document.removeEventListener('touchmove', onDrag);
            document.removeEventListener('touchend', onDragEnd);
        }

        document.addEventListener('DOMContentLoaded', (event) => {
            joystickHandle.addEventListener('mousedown', onDragStart);
            joystickHandle.addEventListener('touchstart', onDragStart, { passive: false });
        });
)JS";

#endif // JS_JOYSTICK_H
