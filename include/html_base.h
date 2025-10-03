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
                <!-- Background circle - Light gray for all areas -->
                <circle cx="150" cy="150" r="150" fill="rgba(200, 200, 200, 0.3)" />
                
                <!-- Turn zones: 70%-100% radius ring, ±15° from horizontal - Green -->
                <!-- Use path to draw ring segments (outer arc - inner arc) -->
                
                <!-- Right turn zone: -15° to +15° (ring between 70% and 100%) -->
                <!-- Upper segment: 0° to -15° -->
                <path d="M 300,150 A 150,150 0 0,0 295,111 L 251,123 A 105,105 0 0,1 255,150 Z" fill="rgba(100, 200, 100, 0.5)" />
                <!-- Lower segment: 0° to +15° -->
                <path d="M 300,150 A 150,150 0 0,1 295,189 L 251,177 A 105,105 0 0,0 255,150 Z" fill="rgba(100, 200, 100, 0.5)" />
                
                <!-- Left turn zone: 165° to 195° (ring between 70% and 100%) -->
                <!-- Upper segment: 180° to 165° -->
                <path d="M 0,150 A 150,150 0 0,1 5,189 L 49,177 A 105,105 0 0,0 45,150 Z" fill="rgba(100, 200, 100, 0.5)" />
                <!-- Lower segment: 180° to 195° -->
                <path d="M 0,150 A 150,150 0 0,0 5,111 L 49,123 A 105,105 0 0,1 45,150 Z" fill="rgba(100, 200, 100, 0.5)" />
                
                <!-- Turn threshold circle (70% radius) - Dashed line (drawn last to be on top) -->
                <circle cx="150" cy="150" r="105" fill="none" stroke="rgba(100, 200, 100, 0.4)" stroke-width="2" stroke-dasharray="5,5" />
                
                <!-- Deadzone circle (15% radius) - Darker gray (drawn last to cover everything) -->
                <circle cx="150" cy="150" r="22.5" fill="rgba(180, 180, 180, 0.5)" />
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
