// File: main.cpp (WebSocket Version)
#include <Arduino.h>
#include <WiFi.h>  // Pico W uses this same header, but it's platform-specific
#include "MotorController.h"
#include "WebServerManager.h"
#include "WebSocketManager.h"

const char *AP_SSID = "PBL_server_ws"; // Use a different SSID for the WS version
const char *AP_PASSWORD = "PBL_pass";

// GPIO definitions
const int LEFT_MOTOR_PIN = 18;
const int LEFT_MOTOR_reverse_PIN = 19;
const int RIGHT_MOTOR_PIN = 20;
const int RIGHT_MOTOR_reverse_PIN = 21;

// LED pin definitions
const int LED_WHITE_COMM_PIN = 5;    // Communication status LED
const int LED_WHITE_MOTOR_PIN = 8;   // Motor status LED
const int LED_RED_EMERGENCY_PIN = 9; // Emergency stop LED
const int EMERGENCY_STOP_PIN = 22; // Physical emergency stop button

// Create instances of all our classes
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN);
WebServerManager webServerManager; // websocket_version の定義を使用
WebSocketManager webSocketManager(motorController);

void setup() {
    // --- Prioritize WiFi Initialization ---
    // On Pico W, it's best practice to initialize WiFi first before other peripherals.
    WiFi.mode(WIFI_AP);
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    bool ap_started = WiFi.softAP(AP_SSID, AP_PASSWORD);

    // --- Defer all other initializations until after WiFi setup ---

    // Initialize Serial communication
    Serial.begin(115200);
    while (!Serial && millis() < 5000); // Wait for serial console
    Serial.println("Booting WebSocket Version...");

    if (ap_started) {
        Serial.print("AP Started Successfully. IP Address: ");
        Serial.println(WiFi.softAPIP());

        // Initialize LED pins now that WiFi is confirmed working
        pinMode(LED_WHITE_COMM_PIN, OUTPUT);
        pinMode(LED_WHITE_MOTOR_PIN, OUTPUT);
        pinMode(LED_RED_EMERGENCY_PIN, OUTPUT);
        pinMode(EMERGENCY_STOP_PIN, INPUT_PULLUP);


        // Set initial LED states to OFF
        digitalWrite(LED_WHITE_COMM_PIN, LOW);
        digitalWrite(LED_WHITE_MOTOR_PIN, LOW);
        digitalWrite(LED_RED_EMERGENCY_PIN, LOW);

        // Initialize and attach motors
        motorController.attach();

        // Start web server and WebSocket server
        webServerManager.begin(); // For serving HTML/CSS/JS
        webSocketManager.begin(); // For WebSocket control commands

        Serial.println("Setup complete. All systems initialized.");

    } else {
        Serial.println("FATAL: AP setup failed! System halted.");
        // Initialize only the red LED to signal the failure.
        pinMode(LED_RED_EMERGENCY_PIN, OUTPUT);
        // Enter an infinite loop to blink the red LED, indicating a critical error.
        while (true) {
            digitalWrite(LED_RED_EMERGENCY_PIN, !digitalRead(LED_RED_EMERGENCY_PIN));
            delay(200); // A fast blink to signify a critical failure
        }
    }
}

// Forward declaration of the enums from the other files
enum class ConnectionStatus;
enum class MotorState;

void checkEmergencyStop() {
    // This function checks the physical emergency stop button.
    // The button is active LOW (INPUT_PULLUP).
    static bool emergency_stop_latched = false;

    if (digitalRead(EMERGENCY_STOP_PIN) == LOW && !emergency_stop_latched) {
        emergency_stop_latched = true; // Latch the state to prevent multiple triggers
        Serial.println("[MAIN] Physical emergency stop button pressed!");
        motorController.emergencyStop(); // Trigger motor controller's emergency stop
        webSocketManager.broadcastEmergencyStop("物理ボタンによる緊急停止が作動しました。"); // Notify clients
    } else if (digitalRead(EMERGENCY_STOP_PIN) == HIGH) {
        // Allow reset only if the button is released
        // The actual reset logic is handled via the "START" button command from the client.
    }
}

void updateLedStatus() {
    unsigned long current_time = millis();

    // Define different blink patterns
    bool slow_blink_state = (current_time / 500) % 2; // 500ms interval
    bool fast_blink_state = (current_time / 150) % 2; // 150ms interval

    // Get current states
    ConnectionStatus conn_status = webSocketManager.getConnectionStatus();
    MotorState motor_state = motorController.getMotorState();

    // --- Red LED: Highest Priority ---
    if (motor_state == MotorState::EMERGENCY_STOP) {
        digitalWrite(LED_RED_EMERGENCY_PIN, HIGH);
        digitalWrite(LED_WHITE_COMM_PIN, LOW);
        digitalWrite(LED_WHITE_MOTOR_PIN, LOW);
        return; // Emergency stop overrides all other statuses
    } else {
        digitalWrite(LED_RED_EMERGENCY_PIN, LOW);
    }

    // --- White LED 1: Communication Status ---
    switch (conn_status) {
        case ConnectionStatus::CONNECTED:
            digitalWrite(LED_WHITE_COMM_PIN, HIGH);
            break;
        case ConnectionStatus::RECONNECTING:
            digitalWrite(LED_WHITE_COMM_PIN, fast_blink_state);
            break;
        case ConnectionStatus::DISCONNECTED:
        default:
            digitalWrite(LED_WHITE_COMM_PIN, slow_blink_state);
            break;
    }

    // --- White LED 2: Motor Status ---
    bool is_ready_to_run = (conn_status == ConnectionStatus::CONNECTED && motorController.isCalibrated());

    if (!is_ready_to_run) {
        digitalWrite(LED_WHITE_MOTOR_PIN, LOW); // OFF: Not connected or not calibrated
    } else {
        // If ready, LED state depends on motor activity
        if (motor_state == MotorState::RUNNING) {
            digitalWrite(LED_WHITE_MOTOR_PIN, HIGH); // SOLID ON: Motor is running
        } else if (motor_state == MotorState::STOPPED) {
            digitalWrite(LED_WHITE_MOTOR_PIN, slow_blink_state); // BLINKING: Ready, but stopped
        } else {
            // OFF for any other state (e.g., reduced power)
            digitalWrite(LED_WHITE_MOTOR_PIN, LOW);
        }
    }
}


void loop() {
    // Loop both managers
    webServerManager.handleClient();
    webSocketManager.loop();

    // Check for physical emergency stop
    checkEmergencyStop();

    // Motor update must still be called
    motorController.update();

    // Update LED status logic
    updateLedStatus();
}
