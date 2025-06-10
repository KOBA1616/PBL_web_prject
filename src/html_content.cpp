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
        const statusDisplay = document.getElementById('status_display');        let isDragging = false;
        let joystickCenterX = 0, joystickCenterY = 0;
        let maxDisplacement = 0; // Will be calculated when joystick is initializedlet lastSentTime = 0;
        const sendInterval = 50; // Milliseconds (increased frequency for smoother control)
        const minSendInterval = 30; // Minimum interval for rapid movements
        const maxSendInterval = 100; // Maximum interval for slow movements
        let consecutiveZeroCommands = 0;
        let isJoystickActive = false;
        let lastJoystickPosition = { x: 0, y: 0 };
        const POSITION_THRESHOLD = 2; // Minimum movement threshold in pixels

        function updateStatus(message) {
            statusDisplay.textContent = message;
        }        function sendControlCommand(command, data = {}) {
            if (command !== 'joystick') { // Only show "Sending command..." for non-joystick commands
                updateStatus('Sending ' + command + ' command...');
            }
            
            let body = { action: command, ...data };
            
            // Add request timeout and retry mechanism
            const controller = new AbortController();
            const timeoutId = setTimeout(() => controller.abort(), 3000); // Reduced timeout to 3 seconds

            fetch('/control', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify(body),
                signal: controller.signal
            })
            .then(response => {
                clearTimeout(timeoutId);
                if (!response.ok) {
                    // Attempt to parse error response as JSON, otherwise use text
                    return response.json().catch(() => response.text()).then(errData => {
                        throw new Error(`HTTP error ${response.status}: ${typeof errData === 'string' ? errData : (errData.status || JSON.stringify(errData))}`);
                    });
                }
                return response.json(); // Expect JSON response from server
            }).then(data => {
                console.log('Success:', data);
                // Check if data is null or undefined
                if (!data) {
                    updateStatus('Warning: Server returned empty response');
                    return;
                }
                
                if (command === 'joystick') {
                    // Check if joystick is at origin
                    if (body.x === 0 && body.y === 0) {
                        updateStatus('Standby'); // Changed from '待機中'
                    } else if (data.status) {
                        updateStatus(data.status); // Update status with server response
                    }
                } else if (data.status) {
                    updateStatus(data.status); // Update status with server response for non-joystick commands
                } else if (command !== 'joystick') { // Avoid clearing status for joystick if no specific status
                    updateStatus(command + ' command sent, no specific status.');
                }// Update UI based on calibration status if provided
                if (data && typeof data.calibrated !== 'undefined') {
                    const joystickBaseElement = document.getElementById('joystick-base'); // Use joystick-base or its container
                    const stopButtonElement = document.getElementById('stop');
                    const startButtonElement = document.getElementById('start');

                    if (data.calibrated) {
                        if (joystickBaseElement) joystickBaseElement.style.opacity = 1;
                        if (stopButtonElement) stopButtonElement.disabled = false;
                        if (startButtonElement) startButtonElement.disabled = true;                    } else {
                        if (joystickBaseElement) joystickBaseElement.style.opacity = 0.7; // Still operational
                        if (stopButtonElement) stopButtonElement.disabled = true;
                        if (startButtonElement) startButtonElement.disabled = false;
                    }
                }
            })            .catch((error) => {
                clearTimeout(timeoutId);
                console.error('Error:', error);
                
                // For joystick commands, fail silently in UI but log the error
                if (command === 'joystick') {
                    console.warn('Joystick command failed (connection issue):', error.message);
                    // Don't update status for joystick failures to avoid UI spam
                    return;
                }
                
                // Determine error type for better user feedback
                let errorMessage = 'Unknown error occurred';
                if (error.name === 'AbortError') {
                    errorMessage = 'Request timeout - please check connection';
                } else if (error.message.includes('NetworkError') || error.message.includes('Failed to fetch')) {
                    errorMessage = 'Network connection lost';
                } else {
                    errorMessage = error.message;
                }
                
                updateStatus(`Error: ${errorMessage}`);
                
                // Implement automatic retry for non-joystick commands
                if (command !== 'joystick' && !error.name === 'AbortError') {
                    setTimeout(() => {
                        console.log(`Retrying ${command} command...`);
                        sendControlCommand(command, data);
                    }, 2000);
                }
                
                // Keep UI operational even on error
                const joystickBaseElement = document.getElementById('joystick-base');
                const stopButtonElement = document.getElementById('stop');
                const startButtonElement = document.getElementById('start');

                if (joystickBaseElement) {
                    joystickBaseElement.style.opacity = 0.6; // Dimmed but operational
                    joystickBaseElement.style.pointerEvents = 'auto';
                }
                if (stopButtonElement) stopButtonElement.disabled = true;
                if (startButtonElement) startButtonElement.disabled = false; // Always allow start attempts
            });
        }        startButton.addEventListener('click', () => sendControlCommand('start'));
        stopButton.addEventListener('click', () => sendControlCommand('stop'));        // Test server connection function
        function testServerConnection() {
            console.log('Testing connection to server...');
            updateStatus('Connecting to server...');
            
            // Set a shorter timeout for the connection test
            const controller = new AbortController();
            const timeoutId = setTimeout(() => controller.abort(), 2000); // 2 second timeout
            
            fetch('/control', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify({ action: 'ping' }),
                signal: controller.signal
            })
            .then(response => {
                clearTimeout(timeoutId);
                console.log('Server response status:', response.status);
                if (response.ok) {
                    return response.json();
                } else {
                    throw new Error(`Server returned status ${response.status}`);
                }
            })
            .then(data => {
                console.log('Server connection successful:', data);
                if (data.calibrated) {
                    updateStatus('Connected. System ready. ESCs calibrated.');
                    // Enable joystick if calibrated
                    const joystickBaseElement = document.getElementById('joystick-base');
                    const stopButtonElement = document.getElementById('stop');
                    const startButtonElement = document.getElementById('start');
                    
                    if (joystickBaseElement) joystickBaseElement.style.opacity = 1;
                    if (stopButtonElement) stopButtonElement.disabled = false;
                    if (startButtonElement) startButtonElement.disabled = true;
                } else {
                    updateStatus('Connected. Press Start to calibrate ESCs.');
                    // Keep joystick disabled until calibrated, but enable start button
                    const joystickBaseElement = document.getElementById('joystick-base');
                    const stopButtonElement = document.getElementById('stop');
                    const startButtonElement = document.getElementById('start');
                    
                    if (joystickBaseElement) joystickBaseElement.style.opacity = 0.5;
                    if (stopButtonElement) stopButtonElement.disabled = true;
                    if (startButtonElement) startButtonElement.disabled = false;
                }
            })
            .catch(error => {
                clearTimeout(timeoutId);
                console.error('Server connection failed:', error);
                
                // Even if connection fails, enable the start button for manual operation
                updateStatus('Connection test failed. You can still try Start Calibration.');
                
                const joystickBaseElement = document.getElementById('joystick-base');
                const stopButtonElement = document.getElementById('stop');
                const startButtonElement = document.getElementById('start');
                
                if (joystickBaseElement) joystickBaseElement.style.opacity = 0.5;
                if (stopButtonElement) stopButtonElement.disabled = true;
                if (startButtonElement) {
                    startButtonElement.disabled = false; // Enable start button even on connection failure
                    console.log('Start button enabled despite connection failure');
                }
                
                // Don't retry automatically if user can manually start
                console.log('Manual operation mode - user can press Start button');
            });
        }function calculateJoystickValues(event) {
            if (!isDragging) return;
            
            let clientX, clientY;
            if (event.type.startsWith('touch')) {
                if (event.touches.length === 0) return; // Safety check
                clientX = event.touches[0].clientX;
                clientY = event.touches[0].clientY;
            } else {
                clientX = event.clientX;
                clientY = event.clientY;
            }

            // Ensure center coordinates are valid
            if (!joystickCenterX || !joystickCenterY || maxDisplacement <= 0) {
                console.warn('Joystick not properly initialized, recalculating...');
                const rect = joystickBase.getBoundingClientRect();
                joystickCenterX = rect.left + rect.width / 2;
                joystickCenterY = rect.top + rect.height / 2;
                
                const baseWidth = joystickBase.offsetWidth;
                const handleWidth = joystickHandle.offsetWidth;
                maxDisplacement = Math.max((baseWidth / 2 - handleWidth / 2), 10);
            }

            // Calculate relative position from joystick center
            let x = clientX - joystickCenterX;
            let y = clientY - joystickCenterY;

            // Constrain to circle boundary
            let angle = Math.atan2(y, x);
            let distance = Math.min(Math.sqrt(x*x + y*y), maxDisplacement);

            let handleX = distance * Math.cos(angle);
            let handleY = distance * Math.sin(angle);

            // Update visual position
            joystickHandle.style.transform = `translate(${handleX}px, ${handleY}px)`;

            // Debug output for troubleshooting
            console.log(`Mouse position: clientX=${clientX}, clientY=${clientY}`);
            console.log(`Joystick center: centerX=${joystickCenterX}, centerY=${joystickCenterY}`);
            console.log(`Raw offset: x=${x}, y=${y}`);
            console.log(`Final coords: handleX=${handleX}, handleY=${handleY}, distance=${distance}, angle=${angle}`);

            // Calculate movement distance from last position
            const movementDistance = Math.sqrt(
                Math.pow(handleX - lastJoystickPosition.x, 2) + 
                Math.pow(handleY - lastJoystickPosition.y, 2)
            );

            const currentTime = Date.now();
            const timeSinceLastSend = currentTime - lastSentTime;
            
            // Send more frequently during debugging to see all movements
            const shouldSend = timeSinceLastSend > 50; // Increased frequency for debugging            if (shouldSend) {
                // Send joystick data: x, y, and angle (optional, but can be useful)
                // Angle in degrees, 0-360, where 0 is to the right
                let angleDegrees = (angle * 180 / Math.PI + 360) % 360;
                
                console.log(`*** SENDING JOYSTICK DATA ***`);
                console.log(`Raw coordinates: handleX=${handleX}, handleY=${handleY}`);
                console.log(`Rounded coordinates: x=${Math.round(handleX)}, y=${Math.round(handleY)}`);
                console.log(`Angle: ${Math.round(angleDegrees)}°, Distance: ${distance}, Max: ${maxDisplacement}`);
                console.log(`Normalized: x=${(handleX/maxDisplacement).toFixed(3)}, y=${(handleY/maxDisplacement).toFixed(3)}`);

                const joystickData = { 
                    x: Math.round(handleX), 
                    y: Math.round(handleY), 
                    angle: Math.round(angleDegrees), 
                    max_d: maxDisplacement 
                };

                console.log('Sending joystick data:', JSON.stringify(joystickData));
                sendControlCommand('joystick', joystickData);
                
                lastSentTime = currentTime;
                lastJoystickPosition = { x: handleX, y: handleY };
                isJoystickActive = true;
            }
        }        function onDragStart(event) {
            console.log('onDragStart called, event type:', event.type);
            isDragging = true;
            isJoystickActive = true;
            joystickHandle.style.cursor = 'grabbing';
            
            // Prevent event propagation to avoid conflicts between base and handle events
            event.stopPropagation();
            
            // Calculate initial position immediately
            calculateJoystickValues(event);
            
            document.addEventListener('mousemove', onDrag);
            document.addEventListener('mouseup', onDragEnd);
            document.addEventListener('touchmove', onDrag, { passive: false });
            document.addEventListener('touchend', onDragEnd);
            event.preventDefault(); // Prevent page scrolling on touch
        }function onDrag(event) {
            if (!isDragging) return;
            console.log('onDrag called, event type:', event.type);
            calculateJoystickValues(event);
            event.preventDefault(); // Prevent page scrolling on touch
        }function onDragEnd() {
            if (!isDragging) return;
            isDragging = false;
            isJoystickActive = false;
            consecutiveZeroCommands = 0;
            joystickHandle.style.cursor = 'grab';
            joystickHandle.style.transform = 'translate(0px, 0px)';
            
            // Send neutral position when joystick is released
            sendControlCommand('joystick', { x: 0, y: 0, angle: 0, max_d: maxDisplacement });
            lastJoystickPosition = { x: 0, y: 0 };
            
            document.removeEventListener('mousemove', onDrag);
            document.removeEventListener('mouseup', onDragEnd);
            document.removeEventListener('touchmove', onDrag);
            document.removeEventListener('touchend', onDragEnd);
        }        // Set up joystick event listeners - Handle gets priority for dragging
        joystickHandle.addEventListener('mousedown', onDragStart);
        joystickHandle.addEventListener('touchstart', onDragStart, { passive: false });
        
        // Add base click-to-move functionality (only when not dragging handle)
        joystickBase.addEventListener('mousedown', function(event) {
            // Only handle clicks directly on the base (not on child elements like handle)
            if (event.target === joystickBase && !isDragging) {
                console.log('Joystick base clicked - moving handle to click position');
                onDragStart(event);
            }
        });
        
        joystickBase.addEventListener('touchstart', function(event) {
            // Only handle touches directly on the base
            if (event.target === joystickBase && !isDragging) {
                console.log('Joystick base touched - moving handle to touch position');
                onDragStart(event);
            }
        }, { passive: false });        // Enhanced initialization with multiple fallback levels
        function initializeSystem() {
            console.log('Initializing system...');
            
            // Immediate joystick enablement (regardless of connection status)
            const joystickBaseElement = document.getElementById('joystick-base');
            const startButtonElement = document.getElementById('start');
            const stopButtonElement = document.getElementById('stop');
            
            // Always allow joystick operation
            if (joystickBaseElement) {
                joystickBaseElement.style.opacity = 0.7; // Semi-transparent for visual indication
                joystickBaseElement.style.pointerEvents = 'auto'; // Ensure clicks work
                console.log('Joystick enabled for immediate use');
            }
            
            // Always enable START button
            if (startButtonElement) {
                startButtonElement.disabled = false;
                console.log('START button enabled');
            }
            
            // Initialize joystick geometry immediately
            if (joystickBase && joystickHandle) {
                const rect = joystickBase.getBoundingClientRect();
                if (rect.width > 0 && rect.height > 0) {
                    joystickCenterX = rect.left + rect.width / 2;
                    joystickCenterY = rect.top + rect.height / 2;
                    maxDisplacement = Math.max((rect.width / 2 - joystickHandle.offsetWidth / 2), 50);
                    console.log(`Joystick geometry initialized: center(${joystickCenterX}, ${joystickCenterY}), radius=${maxDisplacement}`);
                } else {
                    // Fallback for geometry calculation
                    setTimeout(() => {
                        const newRect = joystickBase.getBoundingClientRect();
                        joystickCenterX = newRect.left + newRect.width / 2;
                        joystickCenterY = newRect.top + newRect.height / 2;
                        maxDisplacement = Math.max((newRect.width / 2 - joystickHandle.offsetWidth / 2), 50);
                        console.log(`Joystick geometry fallback: center(${joystickCenterX}, ${joystickCenterY}), radius=${maxDisplacement}`);
                    }, 200);
                }
            }
            
            // Test connection but don't block operation
            setTimeout(() => {
                console.log('Starting connection test...');
                testServerConnection();
            }, 50); // Very quick start
            
            // Emergency status override
            setTimeout(() => {
                if (statusDisplay.textContent.includes('Waiting for connection')) {
                    updateStatus('Ready for operation. Connection status unknown.');
                    console.log('Emergency status override activated');
                }
            }, 1000);
        }
        
        // Enhanced connection testing with better fallback
        function testServerConnection() {
            console.log('Testing connection to server...');
            updateStatus('Testing connection...');
            
            // Quick timeout for faster fallback
            const controller = new AbortController();
            const timeoutId = setTimeout(() => controller.abort(), 1500); // Reduced to 1.5 seconds
            
            fetch('/control', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify({ action: 'ping' }),
                signal: controller.signal
            })
            .then(response => {
                clearTimeout(timeoutId);
                console.log('Server response status:', response.status);
                if (response.ok) {
                    return response.json();
                } else {
                    throw new Error(`Server returned status ${response.status}`);
                }
            })
            .then(data => {
                console.log('Server connection successful:', data);
                if (data.calibrated) {
                    updateStatus('Connected. System ready. ESCs calibrated.');
                    // Enable joystick at full opacity if calibrated
                    const joystickBaseElement = document.getElementById('joystick-base');
                    const stopButtonElement = document.getElementById('stop');
                    const startButtonElement = document.getElementById('start');
                    
                    if (joystickBaseElement) joystickBaseElement.style.opacity = 1;
                    if (stopButtonElement) stopButtonElement.disabled = false;
                    if (startButtonElement) startButtonElement.disabled = true;
                } else {
                    updateStatus('Connected. Press START to calibrate ESCs.');
                    // Keep joystick accessible but semi-transparent
                    const joystickBaseElement = document.getElementById('joystick-base');
                    const stopButtonElement = document.getElementById('stop');
                    const startButtonElement = document.getElementById('start');
                    
                    if (joystickBaseElement) joystickBaseElement.style.opacity = 0.7;
                    if (stopButtonElement) stopButtonElement.disabled = true;
                    if (startButtonElement) startButtonElement.disabled = false;
                }
            })
            .catch(error => {
                clearTimeout(timeoutId);
                console.error('Server connection failed:', error);
                
                // Enable manual operation mode
                updateStatus('Offline mode. START button available.');
                
                const joystickBaseElement = document.getElementById('joystick-base');
                const stopButtonElement = document.getElementById('stop');
                const startButtonElement = document.getElementById('start');
                
                // Keep joystick operational even without connection
                if (joystickBaseElement) {
                    joystickBaseElement.style.opacity = 0.6; // Dimmed but operational
                    joystickBaseElement.style.pointerEvents = 'auto';
                }
                if (stopButtonElement) stopButtonElement.disabled = true;
                if (startButtonElement) {
                    startButtonElement.disabled = false;
                    console.log('Manual operation mode - START button ready');
                }
            });
        }
          // Enhanced DOM initialization with immediate joystick setup
        document.addEventListener('DOMContentLoaded', function(event) {
            console.log('DOM fully loaded - starting enhanced initialization');
            
            // Verify all elements exist
            if (!joystickBase || !joystickHandle || !startButton || !stopButton || !statusDisplay) {
                console.error('Critical DOM elements missing');
                return;
            }
            
            console.log('All DOM elements verified');
            
            // Immediate joystick enablement
            joystickBase.style.opacity = 0.8;
            joystickBase.style.pointerEvents = 'auto';
            startButton.disabled = false;
            
            // Quick geometry setup
            const rect = joystickBase.getBoundingClientRect();
            if (rect.width > 0) {
                joystickCenterX = rect.left + rect.width / 2;
                joystickCenterY = rect.top + rect.height / 2;
                maxDisplacement = Math.max((rect.width / 2 - joystickHandle.offsetWidth / 2), 50);
                console.log('Immediate joystick geometry setup complete');
            }
            
            // Start system initialization
            setTimeout(() => {
                initializeSystem();
            }, 50);
        });
        
        // Fallback initialization for window load
        window.addEventListener('load', function() {
            console.log('Window load fallback triggered');
            setTimeout(() => {
                // Emergency enablement if still waiting
                if (startButton && startButton.disabled) {
                    startButton.disabled = false;
                    console.log('Emergency START button enablement');
                }
                
                if (joystickBase && joystickBase.style.opacity < 0.5) {
                    joystickBase.style.opacity = 0.7;
                    joystickBase.style.pointerEvents = 'auto';
                    console.log('Emergency joystick enablement');
                }
                
                if (statusDisplay && statusDisplay.textContent.includes('Waiting')) {
                    updateStatus('System ready. Connection status unknown.');
                    console.log('Emergency status update');
                }
            }, 300);
        });
        
        // Multiple initialization attempts
        setTimeout(() => {
            if (!joystickCenterX || maxDisplacement <= 0) {
                console.log('Backup joystick initialization');
                const rect = joystickBase.getBoundingClientRect();
                joystickCenterX = rect.left + rect.width / 2;
                joystickCenterY = rect.top + rect.height / 2;
                maxDisplacement = Math.max((rect.width / 2 - joystickHandle.offsetWidth / 2), 50);
            }
        }, 500);
        
        setTimeout(() => {
            if (!joystickCenterX || maxDisplacement <= 0) {
                console.log('Final fallback joystick initialization');
                joystickCenterX = 150; // Default center
                joystickCenterY = 150;
                maxDisplacement = 75; // Default radius
                console.log('Using default joystick geometry');
            }
        }, 1000);

    </script>
</body>
</html>
)HTML";
