// File: main.cpp (WebSocket Version)
#include <Arduino.h>
#include <WiFi.h>
#include "../include/MotorController.h"
#include "../include/WebServerManager.h"
#include "../include/WebSocketManager.h" // 明示的に webscoket_version のヘッダを参照

const char *AP_SSID = "PBL_server_ws"; // Use a different SSID for the WS version
const char *AP_PASSWORD = "PBL_pass";

// GPIO definitions
const int LEFT_MOTOR_PIN = 0;
const int LEFT_MOTOR_reverse_PIN = 1;
const int RIGHT_MOTOR_PIN = 3;
const int RIGHT_MOTOR_reverse_PIN = 4;
const int LED_PIN = LED_BUILTIN;

// Create instances of all our classes
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN);
WebServerManager webServerManager; // websocket_version の定義を使用
WebSocketManager webSocketManager(motorController);

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 5000); // Wait for serial
    Serial.println("Booting WebSocket Version...");

    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, HIGH); // LED on during setup

    motorController.attach();

    // WiFi Setup
    WiFi.mode(WIFI_AP);
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
        Serial.print("AP Started. IP: ");
        Serial.println(WiFi.softAPIP());

        // Start both servers
        webServerManager.begin(); // For serving HTML/CSS/JS
        webSocketManager.begin(); // For control commands

        digitalWrite(LED_PIN, LOW); // LED off to indicate setup complete
    } else {
        Serial.println("AP setup failed!");
        // Blink LED to indicate fatal error
        while (true) {
            digitalWrite(LED_PIN, !digitalRead(LED_PIN));
            delay(200);
        }
    }
    Serial.println("Setup complete.");
}

void loop() {
    // Loop both managers
    webServerManager.handleClient();
    webSocketManager.loop();

    // Motor update must still be called
    motorController.update();

    // Add LED status logic if desired...
}
