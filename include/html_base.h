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
                <!--
                  ジョイスティックの操作エリアの背景です。
                  灰色(#E0E0E0): 前後移動
                  緑色(#90EE90): その場旋回
                  旋回エリアは左右±15°、半径70%以上の領域です。
                -->
                <!-- Base area (light gray) -->
                <circle cx="100" cy="100" r="100" fill="#E0E0E0"/>

                <!-- Turning zones (green) -->
                <path d="M 196.6,74.1 A 100,100 0 0,1 196.6,125.9 L 167.6,118.1 A 70,70 0 0,0 167.6,81.9 Z" fill="#90EE90"/>
                <path d="M 3.4,125.9 A 100,100 0 0,1 3.4,74.1 L 32.4,81.9 A 70,70 0 0,0 32.4,118.1 Z" fill="#90EE90"/>

                <!-- Center area (now also light gray) -->
                <circle cx="100" cy="100" r="70" fill="#E0E0E0"/>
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
