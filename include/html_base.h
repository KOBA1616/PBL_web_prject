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
                  灰色: 前後移動 / 緑色: 旋回
                  その場旋回は、ジョイスティックを左右の端（緑色のエリア）まで大きく倒し、
                  上下の動きを小さくすることで作動します (純粋な旋回運動になります)。
                  それ以外の場合は、斜め移動として扱われます。
                -->
                <path id="joystick-forward" d="M100,100 L50,13 A100,100 0 0,0 150,13 Z" fill="gray"/>
                <path id="joystick-backward" d="M100,100 L150,187 A100,100 0 0,0 50,187 Z" fill="gray"/>
                <path id="joystick-left" d="M100,100 L50,187 A100,100 0 0,0 50,13 Z" fill="green"/>
                <path id="joystick-right" d="M100,100 L150,13 A100,100 0 0,0 150,187 Z" fill="green"/>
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
