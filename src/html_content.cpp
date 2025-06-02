// filepath: c:\Users\ichirou\Documents\PlatformIO\Projects\PBL_web_prject\src\html_content.cpp
// filepath: c:/Users/ichirou/Documents/PlatformIO/Projects/PBL_web_prject/src/html_content.cpp
#include "html_content.h"

const char index_html[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html>
<head>
    <title>Pico W Web Server</title>
    <meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no">
    <style>
        body {
            font-family: Arial, sans-serif;
            display: flex;
            flex-direction: column;
            align-items: center;
            background-color: #f0f0f0;
            padding: 5px; /* Reduced padding */
            box-sizing: border-box;
            min-height: 100vh;
            justify-content: flex-start; /* Align to top */
            overflow: hidden; /* Disable scrolling */
            -webkit-touch-callout: none; /* iOS Safari */
            -webkit-user-select: none; /* Safari */
            -khtml-user-select: none; /* Konqueror HTML */
            -moz-user-select: none; /* Old versions of Firefox */
            -ms-user-select: none; /* Internet Explorer/Edge */
            user-select: none; /* Non-prefixed version, currently supported by Chrome, Edge, Opera and Firefox */
        }
        .action-buttons {
            margin-top: 10px; /* Reduced margin */
            margin-bottom: 10px; /* Reduced margin */
            display: flex;
            gap: 5px; /* Reduced gap */
            flex-wrap: wrap;
            justify-content: center;
        }
        .action-button {
            background-color: #007BFF;
            border: none;
            color: white;
            padding: 10px 20px; /* Adjusted padding */
            text-align: center;
            text-decoration: none;
            display: inline-block;
            font-size: 14px; /* Adjusted font size */
            cursor: pointer;
            border-radius: 8px;
            box-shadow: 0 2px 4px rgba(0,0,0,0.1);
            transition: background-color 0.3s ease;
        }
        .action-button:hover {
            background-color: #0056b3;
        }
        .stop-button {
            background-color: #F44336; /* Red for stop */
        }
        .stop-button:hover {
            background-color: #c33025;
        }

        /* Joystick styles */
        .controls { 
            display: flex; 
            justify-content: center;
            align-items: center;
            margin-top: 5px; /* Reduced margin */
        }
        #joystick-base {
            width: 300px; /* Doubled size */
            height: 300px; /* Doubled size */
            background-color: #cccccc; 
            border-radius: 50%;
            position: relative;
            margin: 20px auto; /* Reduced margin */
            box-shadow: 0 0 10px rgba(0,0,0,0.2);
        }
        #joystick-handle {
            width: 150px; /* Doubled size */
            height: 150px; /* Doubled size */
            background-color: #555555; 
            border-radius: 50%;
            position: absolute;
            top: 75px; /* Adjusted for new base size */
            left: 75px; /* Adjusted for new base size */
            cursor: grab;
            box-shadow: inset 0 0 5px rgba(0,0,0,0.3);
        }
        .button-container { margin-bottom: 20px; }
        button {
            padding: 15px 30px;
            font-size: 18px;
            margin: 5px;
            cursor: pointer;
            border: none;
            border-radius: 5px;
            background-color: #4CAF50;
            color: white;
            box-shadow: 0 2px 4px rgba(0,0,0,0.2);
        }
        button:hover { background-color: #45a049; }
        #status_display {
            margin-top: 10px; /* Reduced margin */
            padding: 8px; /* Reduced padding */
            background-color: #e0e0e0;
            border-radius: 5px;
            min-height: 20px; /* Ensure it's visible even when empty */
            font-weight: bold;
        }
    </style>
</head>
<body>
    <!-- <h1>Pico W Robot Control</h1> --> <!-- Removed h1 tag -->
    <!-- <p>Control your robot using the buttons and joystick below.</p> --> <!-- Removed p tag -->

    <div id="status_display">Waiting for connection...</div>
    <div class="action-buttons">
        <button class="action-button" id="start">Start Calibration</button>
        <button class="action-button stop-button" id="stop">Stop Motors</button>
    </div>

    <div class="controls">
        <div id="joystick-base">
            <div id="joystick-handle"></div>
        </div>
    </div>

    <script>
        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');
        const startButton = document.getElementById('start');
        const stopButton = document.getElementById('stop');
        const statusDisplay = document.getElementById('status_display');

        let isDragging = false;
        let joystickCenterX, joystickCenterY;
        let maxDisplacement = joystickBase.offsetWidth / 2 - joystickHandle.offsetWidth / 2; // Correct calculation

        let lastSentTime = 0;
        const sendInterval = 100; // Milliseconds

        function updateStatus(message) {
            statusDisplay.textContent = message;
        }

        function sendControlCommand(command, data = {}) {
            if (command !== 'joystick') { // Only show "Sending command..." for non-joystick commands
                updateStatus('Sending ' + command + ' command...');
            }
            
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
                    // Attempt to parse error response as JSON, otherwise use text
                    return response.json().catch(() => response.text()).then(errData => {
                        throw new Error(`HTTP error ${response.status}: ${typeof errData === 'string' ? errData : (errData.status || JSON.stringify(errData))}`);
                    });
                }
                return response.json(); // Expect JSON response from server
            })
            .then(data => {
                console.log('Success:', data);
                if (data && data.status) {
                    updateStatus(data.status); // Update status with server response
                } else if (command !== 'joystick') { // Avoid clearing status for joystick if no specific status
                    updateStatus(command + ' command sent, no specific status.');
                }
                // Update UI based on calibration status if provided
                if (typeof data.calibrated !== 'undefined') {
                    if (data.calibrated) {
                        document.getElementById('joystick_container').style.opacity = 1;
                        document.getElementById('stop_button').disabled = false;
                        document.getElementById('start_button').disabled = true;
                    } else {
                        document.getElementById('joystick_container').style.opacity = 0.5;
                        document.getElementById('stop_button').disabled = true;
                        document.getElementById('start_button').disabled = false;
                    }
                }
            })
            .catch((error) => {
                console.error('Error:', error);
                updateStatus(`Error: ${error.message}`); // Update status with error
                // Potentially revert UI to a safe state, e.g., disable joystick if error indicates not calibrated
                document.getElementById('joystick_container').style.opacity = 0.5;
                document.getElementById('stop_button').disabled = true;
                document.getElementById('start_button').disabled = false; // Allow trying to start again
            });
        }

        startButton.addEventListener('click', () => sendControlCommand('start'));
        stopButton.addEventListener('click', () => sendControlCommand('stop'));

        function calculateJoystickValues(event) {
            let x, y;
            if (event.type.startsWith('touch')) {
                x = event.touches[0].clientX - joystickCenterX;
                y = event.touches[0].clientY - joystickCenterY;
            } else {
                x = event.clientX - joystickCenterX;
                y = event.clientY - joystickCenterY;
            }

            let angle = Math.atan2(y, x);
            let distance = Math.min(Math.sqrt(x*x + y*y), maxDisplacement);

            let handleX = distance * Math.cos(angle);
            let handleY = distance * Math.sin(angle);

            joystickHandle.style.transform = `translate(${handleX}px, ${handleY}px)`;

            const currentTime = Date.now();
            if (currentTime - lastSentTime > sendInterval) {
                // Send joystick data: x, y, and angle (optional, but can be useful)
                // Angle in degrees, 0-360, where 0 is to the right
                let angleDegrees = (angle * 180 / Math.PI + 360) % 360;
                sendControlCommand('joystick', { x: handleX, y: handleY, angle: angleDegrees, max_d: maxDisplacement });
                lastSentTime = currentTime;
            }
        }

        function onDragStart(event) {
            isDragging = true;
            joystickHandle.style.cursor = 'grabbing';
            const rect = joystickBase.getBoundingClientRect();
            joystickCenterX = rect.left + rect.width / 2;
            joystickCenterY = rect.top + rect.height / 2;
            maxDisplacement = joystickBase.offsetWidth / 2 - joystickHandle.offsetWidth / 2; // Recalculate on drag start
            document.addEventListener('mousemove', onDrag);
            document.addEventListener('mouseup', onDragEnd);
            document.addEventListener('touchmove', onDrag, { passive: false });
            document.addEventListener('touchend', onDragEnd);
            event.preventDefault(); // Prevent page scrolling on touch
        }

        function onDrag(event) {
            if (!isDragging) return;
            calculateJoystickValues(event);
            event.preventDefault(); // Prevent page scrolling on touch
        }

        function onDragEnd() {
            if (!isDragging) return;
            isDragging = false;
            joystickHandle.style.cursor = 'grab';
            joystickHandle.style.transform = 'translate(0px, 0px)';
            // Send neutral position when joystick is released
            sendControlCommand('joystick', { x: 0, y: 0, angle: 0, max_d: maxDisplacement });
            document.removeEventListener('mousemove', onDrag);
            document.removeEventListener('mouseup', onDragEnd);
            document.removeEventListener('touchmove', onDrag);
            document.removeEventListener('touchend', onDragEnd);
        }

        joystickHandle.addEventListener('mousedown', onDragStart);
        joystickHandle.addEventListener('touchstart', onDragStart, { passive: false });

        // Initial state: disable joystick and stop button until calibrated
        document.addEventListener('DOMContentLoaded', (event) => {
            document.getElementById('joystick_container').style.opacity = 0.5;
            document.getElementById('stop_button').disabled = true;
            document.getElementById('start_button').disabled = false;
            document.getElementById('status_display').textContent = 'Ready. Press Start to calibrate ESCs.';
        });

        // Initial status update
        updateStatus("System ready. Press 'Start Calibration'.");

    </script>
</body>
</html>
)HTML";
