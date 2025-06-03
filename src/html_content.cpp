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
            padding: 5px;
            box-sizing: border-box;
            min-height: 100vh;
            /* justify-content: space-between; */ /* Push controls to bottom - Original */
            justify-content: flex-start; /* Align items from the top */
            overflow: hidden;
            -webkit-touch-callout: none;
            -webkit-user-select: none;
            -khtml-user-select: none;
            -moz-user-select: none;
            -ms-user-select: none;
            user-select: none;
        }
        .action-buttons {
            margin-top: 10px; /* Add space above buttons */
            display: flex;
            flex-direction: column; /* Buttons stacked vertically */
            align-items: center; /* Center buttons in the column */
            gap: 15px; /* Increased gap for larger buttons */
            flex-wrap: wrap;
            justify-content: center;
            margin-bottom: 20px; /* Add space below buttons, before joystick */
            position: relative; /* Keep for potential future layering, though z-index might not be needed now */
            /* z-index: 10; */ /* May not be needed if not overlapping */
        }
        .action-button {
            background-color: #007BFF;
            border: none;
            color: white;
            padding: 15px 30px; 
            text-align: center;
            text-decoration: none;
            display: inline-block;
            font-size: 18px; 
            cursor: pointer;
            border-radius: 8px;
            box-shadow: 0 2px 4px rgba(0,0,0,0.1);
            transition: background-color 0.3s ease;
            width: 200px; /* Fixed width for buttons */
        }
        .action-button:hover {
            background-color: #0056b3;
        }
        #start { /* Style for the Start Calibration button */
            padding: 30px 60px; /* Match stop-button size */
            font-size: 24px;    /* Match stop-button size */
            width: auto;        /* Match stop-button size */
        }
        .stop-button {
            background-color: #F44336; /* Red for stop */
            padding: 30px 60px; /* Double the padding of normal action-button */
            font-size: 24px; /* Larger font for stop button */
            width: auto; /* Auto width for stop button or a larger fixed one if preferred */
        }
        .stop-button:hover {
            background-color: #c33025;
        }

        /* Joystick styles */
        .controls { 
            display: flex; 
            justify-content: center;
            align-items: center;
            width: 100%;
            margin-bottom: 20px; 
            position: relative; 
            /* z-index: 5; */ /* May not be needed if not overlapping */
        }
        #joystick-base {
            width: 300px; /* Restored original size (double of the previous 150px) */
            height: 300px; /* Restored original size */
            background-color: #cccccc; 
            border-radius: 50%;
            position: relative;
            box-shadow: 0 0 10px rgba(0,0,0,0.2);
        }
        #joystick-handle {
            width: 112.5px; /* Increased size 75px * 1.5 */
            height: 112.5px; /* Increased size 75px * 1.5 */
            background-color: #555555; 
            border-radius: 50%;
            position: absolute;
            top: 93.75px; /* Adjusted for new handle size: (300/2) - (112.5/2) */
            left: 93.75px; /* Adjusted for new handle size: (300/2) - (112.5/2) */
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
            margin-top: 10px;
            margin-bottom: 0px; /* ボタンコンテナのmargin-topで調整 */
            padding: 10px;
            background-color: #e0e0e0;
            border-radius: 5px;
            min-height: 24px; /* コンテンツ自体の最小の高さ。パディング込みで要素全体の最小高さは44px */
            font-weight: bold;
            text-align: center;
            width: 100%;       /* 親要素の幅全体を使おうとする */
            max-width: 400px;  /* ただし、最大幅は400pxに制限 */
            box-sizing: border-box; /* paddingとborderをwidth/height計算に含める */
            /* margin-left: auto; margin-right: auto; は親(body)のflex align-items:centerで中央寄せされる */
        }
    </style>
</head>
<body>
    <!--
    現在のHTMLレイアウト図 (CSSによる配置を考慮):

    +-----------------------------------------------------+
    |                 #status_display                     |
    |           (ステータス通知エリア)                    |
    +-----------------------------------------------------+
    |                        (gap)                        |
    +-----------------------------------------------------+
    |            .action-buttons (ボタンコンテナ)         |
    |                                                     |
    |                  +---------------+                  |
    |                  |     START     | (#start)         |
    |                  +---------------+                  |
    |                        (gap)                        |
    |                  +---------------+                  |
    |                  |      STOP     | (#stop)          |
    |                  +---------------+                  |
    |                                                     |
    +-----------------------------------------------------+
    |                        (gap)                        |
    +-----------------------------------------------------+
    |                 .controls (操作エリア)              |
    |                                                     |
    |              +---------------------+                |
    |              |   #joystick-base    |                |
    |              |                     |                |
    |              |   +---------------+   |                |
    |              |   | #joystick-handle|   |                |
    |              |   +---------------+   |                |
    |              |                     |                |
    |              +---------------------+                |
    |                                                     |
    +-----------------------------------------------------+

    主要な配置のポイント:
    - body: flexコンテナ、縦方向 (column)、要素は中央揃え (align-items: center)。
            justify-content: flex-start で要素を上から順に配置。
    - #status_display: 最上部に配置。
    - .action-buttons: status_display の下に配置。ボタンは縦積み。
                       適切なマージンで上下の要素との間隔を確保。
    - .controls: .action-buttons の下に配置。
                 適切なマージンで上の要素との間隔を確保。
    -->
    <div id="status_display">Waiting for connection...</div>
    <div class="action-buttons">
        <button class="action-button" id="start">START</button>
        <button class="action-button stop-button" id="stop">STOP</button>
    </div>

    <div class="controls"> <!-- Joystick will be pushed towards bottom by body's justify-content: space-between -->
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
        let maxDisplacement = joystickBase.offsetWidth / 2 - joystickHandle.offsetWidth / 2; // Correct calculation        let lastSentTime = 0;
        const sendInterval = 50; // Milliseconds (increased frequency for smoother control)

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
                if (command === 'joystick') {
                    // Check if joystick is at origin
                    if (body.x === 0 && body.y === 0) {
                        updateStatus('Standby'); // Changed from '待機中'
                    } else if (data && data.status) {
                        updateStatus(data.status); // Update status with server response
                    }
                } else if (data && data.status) {
                    updateStatus(data.status); // Update status with server response for non-joystick commands
                } else if (command !== 'joystick') { // Avoid clearing status for joystick if no specific status
                    updateStatus(command + ' command sent, no specific status.');
                }
                // Update UI based on calibration status if provided
                if (typeof data.calibrated !== 'undefined') {
                    const joystickBaseElement = document.getElementById('joystick-base'); // Use joystick-base or its container
                    const stopButtonElement = document.getElementById('stop');
                    const startButtonElement = document.getElementById('start');

                    if (data.calibrated) {
                        if (joystickBaseElement) joystickBaseElement.style.opacity = 1;
                        if (stopButtonElement) stopButtonElement.disabled = false;
                        if (startButtonElement) startButtonElement.disabled = true;
                    } else {
                        if (joystickBaseElement) joystickBaseElement.style.opacity = 0.5;
                        if (stopButtonElement) stopButtonElement.disabled = true;
                        if (startButtonElement) startButtonElement.disabled = false;
                    }
                }
            })
            .catch((error) => {
                console.error('Error:', error);
                updateStatus(`Error: ${error.message}`); // Update status with error
                // Potentially revert UI to a safe state, e.g., disable joystick if error indicates not calibrated
                const joystickBaseElement = document.getElementById('joystick-base');
                const stopButtonElement = document.getElementById('stop');
                const startButtonElement = document.getElementById('start');

                if (joystickBaseElement) joystickBaseElement.style.opacity = 0.5;
                if (stopButtonElement) stopButtonElement.disabled = true;
                if (startButtonElement) startButtonElement.disabled = false; // Allow trying to start again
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
            const joystickBaseElement = document.getElementById('joystick-base');
            const stopButtonElement = document.getElementById('stop');
            const startButtonElement = document.getElementById('start');
            const statusDisplayElement = document.getElementById('status_display');

            if (joystickBaseElement) joystickBaseElement.style.opacity = 0.5;
            if (stopButtonElement) stopButtonElement.disabled = true;
            if (startButtonElement) startButtonElement.disabled = false;
            if (statusDisplayElement) statusDisplayElement.textContent = 'Ready. Press Start to calibrate ESCs.';
        });

        // Initial status update
        updateStatus("System ready. Press 'Start Calibration'.");

    </script>
</body>
</html>
)HTML";
