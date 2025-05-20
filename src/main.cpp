// File: main.cpp
#include <Arduino.h>
#include <WiFi.h>        // For Pico W WiFi
#include <WebServer.h>   // Using standard WebServer library for Pico
#include <Servo.h>       // For ESC control

// Wi-Fi credentials
const char *WIFI_SSID = "OIT-AirLAN.1x"; // Wi-FiのSSIDに置き換えてください
const char *WIFI_PASSWORD = "Koba588416"; // Wi-Fiのパスワードに置き換えてください
String hostname = "e1423047";
// Static IP Address settings

//http://192.168.1.184/
IPAddress local_IP(192, 168, 1, 184); // 例: Pico Wに設定したいIPアドレス
IPAddress gateway(192, 168, 1, 1);    // 例: ルーターのIPアドレス
IPAddress subnet(255, 255, 255, 0);  // 例: サブネットマスク

// GPIO definitions for motors
const int LEFT_MOTOR_PIN = 0;  // 左モーターESCの信号線が接続されているGPIOピン (D0)
const int RIGHT_MOTOR_PIN = 1; // 右モーターESCの信号線が接続されているGPIOピン (D1)

// ESC Pulse definitions (microseconds)
const uint16_t ESC_PULSE_STOP_US = 1500;
const uint16_t ESC_PULSE_FORWARD_MEDIUM_US = 1700;
const uint16_t ESC_PULSE_FORWARD_HIGH_US = 1900;
const uint16_t ESC_PULSE_REVERSE_MEDIUM_US = 1300;

// Servo objects for ESCs
Servo leftMotor;
Servo rightMotor;

// WebServer object
WebServer server(80); // Changed from PicoWebServer to WebServer

// HTML content (remains the same as before)
const char *html_content = R"RAW_STRING(
<!DOCTYPE html>
<html>
<head>
    <title>Pico W Web Server</title>
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <style>
        body {
            font-family: Arial, sans-serif;
            display: flex;
            flex-direction: column;
            align-items: center;
            background-color: #f0f0f0;
            padding: 10px; 
            box-sizing: border-box; 
            min-height: 100vh; 
            justify-content: space-around; 
        }
        .action-buttons {
            margin-top: 15px; 
            margin-bottom: 20px; 
            display: flex;
            gap: 10px; 
            flex-wrap: wrap; 
            justify-content: center;
        }
        .action-button {
            background-color: #007BFF;
            border: none;
            color: white;
            padding: 12px 24px; 
            text-align: center;
            text-decoration: none;
            display: inline-block;
            font-size: 16px; 
            cursor: pointer;
            border-radius: 8px;
            box-shadow: 0 2px 4px rgba(0,0,0,0.1); 
            transition: background-color 0.3s ease;
        }
        .action-button:hover {
            background-color: #0056b3;
        }
        .stop-button {
            background-color: #F44336; 
        }
        .stop-button:hover {
            background-color: #c33025;
        }
        .controls { 
            display: flex; 
            justify-content: center;
            align-items: center;
            margin-top: 10px; 
        }
        #joystick-base {
            width: 180px; 
            height: 180px; 
            background-color: #cccccc; 
            border-radius: 50%;
            position: relative;
            box-shadow: inset 0 0 10px rgba(0,0,0,0.5), 0 5px 10px rgba(0,0,0,0.2);
            cursor: pointer; 
        }
        #joystick-handle {
            width: 70px;  
            height: 70px; 
            background-color: #555555; 
            border-radius: 50%;
            position: absolute;
            top: 50%;
            left: 50%;
            transform: translate(-50%, -50%);
            box-shadow: 0 3px 5px rgba(0,0,0,0.3);
            pointer-events: none; 
        }
    </style>
</head>
<body>
    <div class="action-buttons">
        <button class="action-button" id="start">Start</button>
        <button class="action-button stop-button" id="stop">Stop</button>
    </div>
    <div class="controls">
        <div id="joystick-base">
            <div id="joystick-handle"></div>
        </div>
    </div>
    <script>
        function sendCommand(command) {
            console.log('Sending command:', command);
            fetch('/control', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/x-www-form-urlencoded',
                },
                body: command
            })
            .then(response => {
                if (!response.ok) {
                    console.error('Command failed:', response.status, response.statusText);
                } else {
                    console.log('Command successful');
                }
            })
            .catch(error => console.error('Error sending command:', error));
        }

        document.getElementById('start').addEventListener('click', () => {
            sendCommand('action=start');
        });

        document.getElementById('stop').addEventListener('click', () => {
            sendCommand('action=stop');
        });

        const joystickBase = document.getElementById('joystick-base');
        const joystickHandle = document.getElementById('joystick-handle');
        let isDragging = false;
        let lastDirection = '';
        let lastSentDirection = ''; // To avoid sending too many direction commands

        function handleJoystickMove(event) {
            if (!isDragging) return;
            event.preventDefault(); 
            const rect = joystickBase.getBoundingClientRect();
            let clientX, clientY;
            if (event.type.startsWith('touch')) {
                clientX = event.touches[0].clientX;
                clientY = event.touches[0].clientY;
            } else {
                clientX = event.clientX;
                clientY = event.clientY;
            }
            const x = clientX - rect.left;
            const y = clientY - rect.top;
            const centerX = rect.width / 2;
            const centerY = rect.height / 2;
            let deltaX = x - centerX;
            let deltaY = y - centerY;
            const baseRadius = joystickBase.offsetWidth / 2;
            const handleRadius = joystickHandle.offsetWidth / 2;
            const maxDisplacement = baseRadius - handleRadius;
            let currentDistance = Math.sqrt(deltaX * deltaX + deltaY * deltaY);
            let constrainedX = deltaX;
            let constrainedY = deltaY;

            if (currentDistance > maxDisplacement) {
                const scale = maxDisplacement / currentDistance;
                constrainedX = deltaX * scale;
                constrainedY = deltaY * scale;
            }

            joystickHandle.style.left = (centerX + constrainedX) + 'px';
            joystickHandle.style.top = (centerY + constrainedY) + 'px';

            const angle = Math.atan2(deltaY, deltaX) * 180 / Math.PI;
            let direction = '';

            if (currentDistance < handleRadius / 2) { // Dead zone in the center
                direction = 'center';
            } else if (angle > -45 && angle <= 45) {
                direction = 'right';
            } else if (angle > 45 && angle <= 135) {
                direction = 'down';
            } else if (angle > 135 || angle <= -135) {
                direction = 'left';
            } else if (angle > -135 && angle <= -45) {
                direction = 'up';
            }
            
            if (direction !== lastDirection) {
                console.log(`Joystick: Direction \${direction} (X: \${constrainedX.toFixed(2)}, Y: \${constrainedY.toFixed(2)})`);
                lastDirection = direction;
                if (direction !== lastSentDirection) {
                    sendCommand(`direction=\${direction}`);
                    lastSentDirection = direction;
                }
            }
        }

        function stopJoystickDrag() {
            if (!isDragging) return;
            isDragging = false;
            joystickHandle.style.left = '50%';
            joystickHandle.style.top = '50%';
            console.log('Joystick released, centered.');
            if (lastSentDirection !== 'center') {
                 sendCommand('direction=center'); // Send center command on release
                 lastSentDirection = 'center';
            }
            lastDirection = ''; 
        }

        joystickBase.addEventListener('mousedown', (event) => {
            isDragging = true;
            handleJoystickMove(event); 
        });
        document.addEventListener('mousemove', handleJoystickMove);
        document.addEventListener('mouseup', stopJoystickDrag);
        joystickBase.addEventListener('touchstart', (event) => {
            isDragging = true;
            handleJoystickMove(event); 
        }, { passive: false }); 
        document.addEventListener('touchmove', handleJoystickMove, { passive: false });
        document.addEventListener('touchend', stopJoystickDrag);
        document.addEventListener('touchcancel', stopJoystickDrag); 
    </script>
</body>
</html>
)RAW_STRING";

void handleRoot() {
    server.send(200, "text/html", html_content);
}

void handleControl() {
    if (server.method() != HTTP_POST) {
        server.send(405, "text/plain", "Method Not Allowed");
        return;
    }

    String action = "";
    String direction = "";

    if (server.hasArg("action")) {
        action = server.arg("action");
        Serial.print("Action: ");
        Serial.println(action);

        if (action == "start") {
            Serial.println("Command: Start");
            // Ensure motors are stopped initially or perform arming sequence if needed
            leftMotor.writeMicroseconds(ESC_PULSE_STOP_US);
            rightMotor.writeMicroseconds(ESC_PULSE_STOP_US);
        } else if (action == "stop") {
            Serial.println("Command: Stop");
            leftMotor.writeMicroseconds(ESC_PULSE_STOP_US);
            rightMotor.writeMicroseconds(ESC_PULSE_STOP_US);
        }
    } else if (server.hasArg("direction")) {
        direction = server.arg("direction");
        Serial.print("Direction: ");
        Serial.println(direction);

        if (direction == "up") {
            leftMotor.writeMicroseconds(ESC_PULSE_FORWARD_HIGH_US);
            rightMotor.writeMicroseconds(ESC_PULSE_FORWARD_HIGH_US);
        } else if (direction == "down") {
            leftMotor.writeMicroseconds(ESC_PULSE_REVERSE_MEDIUM_US);
            rightMotor.writeMicroseconds(ESC_PULSE_REVERSE_MEDIUM_US);
        } else if (direction == "left") {
            leftMotor.writeMicroseconds(ESC_PULSE_REVERSE_MEDIUM_US);
            rightMotor.writeMicroseconds(ESC_PULSE_FORWARD_MEDIUM_US);
        } else if (direction == "right") {
            leftMotor.writeMicroseconds(ESC_PULSE_FORWARD_MEDIUM_US);
            rightMotor.writeMicroseconds(ESC_PULSE_REVERSE_MEDIUM_US);
        } else if (direction == "center") {
            leftMotor.writeMicroseconds(ESC_PULSE_STOP_US);
            rightMotor.writeMicroseconds(ESC_PULSE_STOP_US);
        }
    } else {
        Serial.println("No valid command received.");
    }

    server.send(200, "text/plain", "Command Received");
}

void setup() {
    Serial.begin(115200);
    delay(100); // Wait for serial to initialize

    Serial.println("Pico W Web Control Setup");

    // Initialize Motors
    leftMotor.attach(LEFT_MOTOR_PIN);
    rightMotor.attach(RIGHT_MOTOR_PIN);

    // ESC Calibration Sequence based on requirements
    Serial.println("Starting ESC calibration sequence...");
    Serial.println("Step 1: Sending MAX pulse (e.g., full throttle signal).");
    leftMotor.writeMicroseconds(ESC_PULSE_FORWARD_HIGH_US); // Max throttle pulse
    rightMotor.writeMicroseconds(ESC_PULSE_FORWARD_HIGH_US);
    delay(3000); // Hold max pulse for a few seconds (adjust as per ESC manual)

    Serial.println("Step 2: Sending MIN (STOP) pulse (e.g., neutral/stop signal).");
    leftMotor.writeMicroseconds(ESC_PULSE_STOP_US); // Min/neutral throttle pulse
    rightMotor.writeMicroseconds(ESC_PULSE_STOP_US);
    delay(3000); // Hold min pulse for a few seconds (adjust as per ESC manual)
    delay(3000); // Added delay as per user request
    Serial.println("ESC calibration sequence complete. Motors should be armed and stopped.");
    delay(1000); // Give ESCs time to settle after calibration

    // Connect to Wi-Fi with retry logic
    Serial.print("Configuring static IP address: ");
    Serial.println(local_IP);
    WiFi.config(local_IP, gateway, subnet); // Configure static IP. This function returns void.
    // Serial.println("STA Failed to configure"); // This check is removed as WiFi.config for Pico core returns void.
                                              // If config fails, WiFi.begin() will likely fail, which is handled by retry logic.

    Serial.print("Connecting to WiFi: ");
    Serial.println(WIFI_SSID);
    WiFi.setHostname(hostname.c_str()); // Set hostname
    WiFi.mode(WIFI_STA); // Set WiFi to station mode

    bool connected = false;
    int connect_timeout_ms = 15000; // 15 seconds timeout for each attempt

    // First attempt
    Serial.println("Attempt 1: Connecting to WiFi...");
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    unsigned long start_time = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start_time) < connect_timeout_ms) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        connected = true;
    } else {
        Serial.println("Attempt 1 failed. Retrying (Attempt 2)...");
        WiFi.disconnect(true); // Disconnect WiFi
        delay(1000); // Wait a bit before retrying
        
        // Second attempt
        WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
        start_time = millis();
        Serial.println("Attempt 2: Connecting to WiFi...");
        while (WiFi.status() != WL_CONNECTED && (millis() - start_time) < connect_timeout_ms) {
            delay(500);
            Serial.print(".");
        }
        Serial.println();
        if (WiFi.status() == WL_CONNECTED) {
            connected = true;
        }
    }

    if (connected) {
        Serial.println("");
        Serial.println("WiFi connected!");
        Serial.print("IP Address: ");
        Serial.println(WiFi.localIP());

        // Setup WebServer routes
        server.on("/", HTTP_GET, handleRoot);
        server.on("/control", HTTP_POST, handleControl);

        // Start server
        server.begin();
        Serial.println("HTTP server started");
    } else {
        Serial.println("");
        Serial.println("WiFi connection failed after 2 attempts. System halted.");
        Serial.println("Please check SSID/Password, network availability, and antenna connection.");
        // Enter a permanent loop to indicate failure, optionally blink an LED
        while (true) {
            // You could add LED blinking here to indicate the error state
            delay(1000);
        }
    }
}

void loop() {
    server.handleClient();
    // Add any other non-blocking tasks here
}
