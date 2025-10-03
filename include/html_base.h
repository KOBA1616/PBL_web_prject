// HTML Base Structure - 基本HTML構造
#ifndef HTML_BASE_H
#define HTML_BASE_H

#include <Arduino.h>

// HTML基本構造
const char html_header[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="ja">
<head>
    <meta charset="UTF-8">
    <title>Pico W Web Server</title>
    <meta name="viewport" content="width=device-width, initial-scale=1.0, user-scalable=no">
    <meta http-equiv="Content-Type" content="text/html; charset=UTF-8">
    <style>
)HTML";

const char html_body_start[] PROGMEM = R"HTML(    </style>
</head>
<body>
    <button id="refresh-button" onclick="location.reload()">&#x21bb;</button>
    <div id="connection-overlay">
        <div id="connection-status-text"></div>
    </div>
    <!-- DEVICE_STATUS_INJECTION -->

    <div id="status_display">Waiting for connection...</div>

    <div class="action-buttons" id="control-buttons">
        <button class="action-button" id="start">START</button>
        <button class="action-button stop-button" id="stop">STOP</button>
    </div>

    <div class="controls" id="joystick-container">
        <div id="joystick-base">
            <svg id="joystick-background" viewBox="0 0 300 300" preserveAspectRatio="none">
                <!-- Forward/Backward zone (top and bottom) - Gray -->
                <path d="M 150,0 L 300,150 L 150,150 Z" fill="rgba(150, 150, 150, 0.3)" />
                <path d="M 150,0 L 0,150 L 150,150 Z" fill="rgba(150, 150, 150, 0.3)" />
                <path d="M 150,300 L 300,150 L 150,150 Z" fill="rgba(150, 150, 150, 0.3)" />
                <path d="M 150,300 L 0,150 L 150,150 Z" fill="rgba(150, 150, 150, 0.3)" />
                <!-- Left/Right turn zone (left and right) - Green -->
                <path d="M 0,150 L 150,0 L 150,150 Z" fill="rgba(100, 200, 100, 0.3)" />
                <path d="M 0,150 L 150,300 L 150,150 Z" fill="rgba(100, 200, 100, 0.3)" />
                <path d="M 300,150 L 150,0 L 150,150 Z" fill="rgba(100, 200, 100, 0.3)" />
                <path d="M 300,150 L 150,300 L 150,150 Z" fill="rgba(100, 200, 100, 0.3)" />
            </svg>
            <div id="joystick-handle"></div>
        </div>
    </div>

    <script>
)HTML";

const char html_footer[] PROGMEM = R"HTML(
    </script>
</body>
</html>
)HTML";

#endif // HTML_BASE_H
