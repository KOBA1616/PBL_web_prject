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
                <!-- Deadzone circle (15% radius) - Light gray -->
                <circle cx="150" cy="150" r="22.5" fill="rgba(200, 200, 200, 0.5)" />
                
                <!-- Forward/Backward zones (vertical) - Gray -->
                <path d="M 150,0 A 150,150 0 0,1 189.5,11.3 L 150,150 Z" fill="rgba(150, 150, 150, 0.3)" />
                <path d="M 150,0 A 150,150 0 0,0 110.5,11.3 L 150,150 Z" fill="rgba(150, 150, 150, 0.3)" />
                <path d="M 150,300 A 150,150 0 0,0 189.5,288.7 L 150,150 Z" fill="rgba(150, 150, 150, 0.3)" />
                <path d="M 150,300 A 150,150 0 0,1 110.5,288.7 L 150,150 Z" fill="rgba(150, 150, 150, 0.3)" />
                
                <!-- Turn zones (±15° from horizontal, 70% radius and beyond) - Green -->
                <!-- Right turn zone (outer ring only) -->
                <path d="M 255,150 A 105,105 0 0,1 248.3,177.5 L 178,165 A 45,45 0 0,0 195,150 Z" fill="rgba(100, 200, 100, 0.5)" />
                <path d="M 255,150 A 105,105 0 0,0 248.3,122.5 L 178,135 A 45,45 0 0,1 195,150 Z" fill="rgba(100, 200, 100, 0.5)" />
                
                <!-- Left turn zone (outer ring only) -->
                <path d="M 45,150 A 105,105 0 0,0 51.7,177.5 L 122,165 A 45,45 0 0,1 105,150 Z" fill="rgba(100, 200, 100, 0.5)" />
                <path d="M 45,150 A 105,105 0 0,1 51.7,122.5 L 122,135 A 45,45 0 0,0 105,150 Z" fill="rgba(100, 200, 100, 0.5)" />
                
                <!-- Turn threshold circle (70% radius) - Thin line -->
                <circle cx="150" cy="150" r="105" fill="none" stroke="rgba(100, 200, 100, 0.4)" stroke-width="2" stroke-dasharray="5,5" />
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
