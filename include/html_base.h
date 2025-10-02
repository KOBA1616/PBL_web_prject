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
            <svg id="joystick-svg" width="100%" height="100%" viewBox="0 0 200 200">
                <circle cx="100" cy="100" r="100" fill="#cccccc"/>
                <path id="joystick-forward" d="M100,100 L40,40 A80,80 0 0,1 160,40 Z" fill="transparent"/>
                <path id="joystick-backward" d="M100,100 L40,160 A80,80 0 0,0 160,160 Z" fill="transparent"/>
                <path id="joystick-left" d="M100,100 L40,40 A80,80 0 0,0 40,160 Z" fill="transparent"/>
                <path id="joystick-right" d="M100,100 L160,40 A80,80 0 0,1 160,160 Z" fill="transparent"/>
            </svg>
            <div id="joystick-handle"></div>
        </div>
    </div>
    <div id="joystick-status"></div>

    <script>
)HTML";

const char html_footer[] PROGMEM = R"HTML(
    </script>
</body>
</html>
)HTML";

#endif // HTML_BASE_H
