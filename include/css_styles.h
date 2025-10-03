// CSS Styles - スタイルシート定義
#ifndef CSS_STYLES_H
#define CSS_STYLES_H

#include <Arduino.h>

const char css_styles[] PROGMEM = R"CSS(
        body {
            font-family: Arial, sans-serif;
            display: flex;
            flex-direction: column;
            align-items: center;
            background-color: #f0f0f0;
            padding: 5px;
            box-sizing: border-box;
            min-height: 100vh;
            justify-content: flex-start;
            overflow: hidden;
            -webkit-touch-callout: none;
            -webkit-user-select: none;
            -khtml-user-select: none;
            -moz-user-select: none;
            -ms-user-select: none;
            user-select: none;
        }
        .action-buttons {
            margin-top: 10px;
            display: flex;
            flex-direction: column;
            align-items: center;
            gap: 15px;
            flex-wrap: wrap;
            justify-content: center;
            margin-bottom: 20px;
            position: relative;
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
            width: 200px;
        }
        .action-button:hover {
            background-color: #0056b3;
        }
        #start {
            padding: 30px 60px;
            font-size: 24px;
            width: auto;
        }
        .stop-button {
            background-color: #F44336;
            padding: 30px 60px;
            font-size: 24px;
            width: auto;
        }
        .stop-button:hover {
            background-color: #c33025;
        }
        #refresh-button {
            position: fixed;
            top: 75px;
            right: 15px;
            width: 50px;
            height: 50px;
            background-color: #6c757d;
            color: white;
            border: none;
            border-radius: 50%;
            font-size: 24px;
            line-height: 50px;
            text-align: center;
            cursor: pointer;
            box-shadow: 0 2px 5px rgba(0,0,0,0.2);
            z-index: 10001; /* Ensure it's above the connection overlay */
        }
        #refresh-button:hover {
            background-color: #5a6268;
        }
        .controls {
            display: flex;
            justify-content: center;
            align-items: center;
            width: 100%;
            margin-bottom: 20px;
            position: relative;
        }
        #joystick-base {
            width: 300px;
            height: 300px;
            background-color: #cccccc;
            border-radius: 50%;
            position: relative;
            margin: 50px auto;
            box-shadow: 0 0 10px rgba(0,0,0,0.2);
            overflow: hidden;
        }
        #joystick-background {
            position: absolute;
            top: 0;
            left: 0;
            width: 100%;
            height: 100%;
            pointer-events: none;
        }
        #joystick-handle {
            width: 120px;
            height: 120px;
            background-color: #555555;
            border-radius: 50%;
            position: absolute;
            top: 90px;
            left: 90px;
            cursor: grab;
            box-shadow: inset 0 0 5px rgba(0,0,0,0.3);
            z-index: 10;
        }
        #joystick-status {
            margin-top: 15px;
            padding: 8px;
            background-color: #f8f9fa;
            border: 1px solid #dee2e6;
            border-radius: 5px;
            font-size: 16px;
            font-weight: bold;
            text-align: center;
            width: 100%;
            max-width: 400px;
            box-sizing: border-box;
            min-height: 20px;
        }
        #status_display {
            margin-top: 10px;
            margin-bottom: 0px;
            padding: 10px;
            background-color: #e0e0e0;
            border-radius: 5px;
            height: 48px;           /* Fixed height for 2 lines */
            min-height: 48px;
            max-height: 48px;
            overflow: hidden;       /* Hide overflow if text is too long */
            font-weight: bold;
            text-align: center;
            width: 100%;
            max-width: 400px;
            box-sizing: border-box;
            display: flex;
            align-items: center;
            justify-content: center;
            line-height: 1.3;       /* Comfortable line spacing */
        }
        #connection-overlay {
            position: fixed;
            top: 0;
            left: 0;
            width: 100%;
            height: 100%;
            background: rgba(0, 0, 0, 0.8);
            color: white;
            display: flex;
            justify-content: center;
            align-items: center;
            z-index: 10000;
            text-align: center;
            flex-direction: column;
            font-size: 24px;
            padding: 20px;
            box-sizing: border-box;
        }
        #connection-overlay.hidden {
            display: none;
        }
)CSS";

#endif // CSS_STYLES_H
