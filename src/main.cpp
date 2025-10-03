#include <Arduino.h>
#include <WiFi.h>
#include "MotorController.h"
#include "WebServerManager.h"
#include "WebSocketManager.h"
#include "StatusIndicator.h"

const char *AP_SSID = "PBL_server_ws";
const char *AP_PASSWORD = "PBL_pass";

// GPIO definitions
const int LEFT_MOTOR_PIN = 18;
const int LEFT_MOTOR_reverse_PIN = 19;
const int RIGHT_MOTOR_PIN = 20;
const int RIGHT_MOTOR_reverse_PIN = 21;
const int EMERGENCY_STOP_PIN = 22;

// Create instances of all our classes
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN);
WebServerManager webServerManager(motorController);  // Serves index.html via HTTP and handles /control endpoint
WebSocketManager webSocketManager(motorController);  // Monitors connection status for LED control
StatusIndicator statusIndicator;

void setup() {
    WiFi.mode(WIFI_AP);
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    bool ap_started = WiFi.softAP(AP_SSID, AP_PASSWORD);

    Serial.begin(115200);
    while (!Serial && millis() < 5000);
    Serial.println("Booting System...");
    Serial.println("Primary: HTTP POST for control");
    Serial.println("Secondary: WebSocket for connection monitoring");

    if (ap_started) {
        Serial.print("AP Started Successfully. IP Address: ");
        Serial.println(WiFi.softAPIP());

        statusIndicator.begin(); // Initialize all LEDs
        pinMode(EMERGENCY_STOP_PIN, INPUT_PULLUP);

        motorController.attach();
        webSocketManager.begin();
        webServerManager.setWebSocketManager(&webSocketManager);
        webServerManager.begin();

        Serial.println("Setup complete. All systems initialized.");

    } else {
        Serial.println("FATAL: AP setup failed! System halted.");
        pinMode(LED_RED_EMERGENCY_PIN_SI, OUTPUT); // Use pin from StatusIndicator
        while (true) {
            digitalWrite(LED_RED_EMERGENCY_PIN_SI, !digitalRead(LED_RED_EMERGENCY_PIN_SI));
            delay(200);
        }
    }
}

void checkEmergencyStop() {
    static bool emergency_stop_latched = false;
    if (digitalRead(EMERGENCY_STOP_PIN) == LOW && !emergency_stop_latched) {
        emergency_stop_latched = true;
        Serial.println("[MAIN] Physical emergency stop button pressed!");
        motorController.emergencyStop();
        webSocketManager.broadcastEmergencyStop("物理ボタンによる緊急停止が作動しました。");
    }
}

void loop() {
    webServerManager.handleClient();
    webSocketManager.loop();
    checkEmergencyStop();
    motorController.update();

    // Centralized status update
    statusIndicator.update(
        webSocketManager.getConnectionStatus(),
        motorController.getMotorState(),
        motorController.isCalibrating()
    );
}
