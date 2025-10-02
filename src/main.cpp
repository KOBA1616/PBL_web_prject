// File: main.cpp (WebSocket Version)
#include <Arduino.h>
#include <WiFi.h>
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
const int EMERGENCY_STOP_PIN = 22; // ★ 追加: Emergency stop button pin

// Create instances of all our classes
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN, EMERGENCY_STOP_PIN);
WebServerManager webServerManager; // websocket_version の定義を使用
WebSocketManager webSocketManager(motorController);

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 5000); // Wait for serial
    Serial.println("Booting WebSocket Version...");

    // WiFi Setup
    WiFi.mode(WIFI_AP);
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
        Serial.print("AP Started. IP: ");
        Serial.println(WiFi.softAPIP());

        // Initialize LED pins
        pinMode(LED_WHITE_COMM_PIN, OUTPUT);
        pinMode(LED_WHITE_MOTOR_PIN, OUTPUT);
        pinMode(LED_RED_EMERGENCY_PIN, OUTPUT);

        // ★ 追加: Initialize the emergency stop button pin
        pinMode(EMERGENCY_STOP_PIN, INPUT_PULLUP);

        // Turn off all LEDs initially
        digitalWrite(LED_WHITE_COMM_PIN, LOW);
        digitalWrite(LED_WHITE_MOTOR_PIN, LOW);
        digitalWrite(LED_RED_EMERGENCY_PIN, LOW);

        // Attach motors
        motorController.attach();

        // Start both servers
        webServerManager.begin(); // For serving HTML/CSS/JS
        webSocketManager.begin(); // For control commands

    } else {
        Serial.println("AP setup failed!");
        // If WiFi fails, we can still try to use LEDs if they are on safe pins.
        // Let's initialize them here to signal the error.
        pinMode(LED_RED_EMERGENCY_PIN, OUTPUT);
        // Blink RED LED to indicate fatal error
        while (true) {
            digitalWrite(LED_RED_EMERGENCY_PIN, !digitalRead(LED_RED_EMERGENCY_PIN));
            delay(200);
        }
    }
    Serial.println("Setup complete.");
}

// Forward declaration of the enums from the other files
enum class ConnectionStatus;
enum class MotorState;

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
    switch (motor_state) {
        case MotorState::RUNNING:
            digitalWrite(LED_WHITE_MOTOR_PIN, HIGH);
            break;
        case MotorState::STOPPED:
        case MotorState::REDUCED_POWER:
        default:
            digitalWrite(LED_WHITE_MOTOR_PIN, slow_blink_state);
            break;
    }
}


void loop() {
    // Check for physical emergency stop first
    motorController.checkEmergencyButton();

    // Loop both managers
    webServerManager.handleClient();
    webSocketManager.loop();

    // Motor update must still be called
    motorController.update();

    // Update LED status logic
    updateLedStatus();
}
