// File: main.cpp
#include <Arduino.h>
#include <WiFi.h>        // For Pico W WiFi
#include "MotorController.h" // Include the MotorController header
#include "MotionProcessor.h" // Include the MotionProcessor header
// #include <LittleFS.h>    // For reading HTML file from filesystem (used by WebServerManager)
#include "WebServerManager.h" // Include the new WebServerManager header
// #include "Logger.h"           // Logger disabled

const char *AP_SSID = "PBL_server";
const char *AP_PASSWORD = "PBL_pass";

// GPIO definitions for motors (passed to MotorController)
const int LEFT_MOTOR_PIN = 0;
const int LEFT_MOTOR_reverse_PIN = 1;
const int RIGHT_MOTOR_PIN = 3;
const int RIGHT_MOTOR_reverse_PIN = 4;

// LED pin definition (Pico W built-in LED)
const int LED_PIN = LED_BUILTIN; // Built-in LED on Pico W

// Create MotorController instance (no logger)
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN);

// Create MotionProcessor instance
MotionProcessor motionProcessor(motorController);

// Create WebServerManager instance (with MotionProcessor)
WebServerManager webServerManager(motorController, motionProcessor);

void setup() {
    Serial.begin(115200);
    
    // LED設定：電源投入時に点灯
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, HIGH); // LED点灯
    
    // シリアルポートが開くまで少し待つ (特にネイティブUSBの場合)
    while (!Serial && millis() < 5000) {
        delay(100);
    }
    Serial.println("Serial Test: Setup complete. Minimal functions.");
    Serial.println("[BOOT] System booting...");
    Serial.println("[POWER] LED turned ON - System powered up successfully.");
    Serial.println("[MOTOR] Motor controller initializing...");
    motorController.attach(); // Attach should also use logger if it has messages
    
    // ESCキャリブレーションとパルス信号は手動実行のみ（自動実行しない）
    Serial.println("[MOTOR] Motor controller attached. Pulse signals and ESC calibration must be started manually via web interface.");    Serial.println("[WIFI] AP initialization starting...");
    WiFi.mode(WIFI_AP);
    if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
        Serial.print("[WIFI] AP started successfully: ");
        Serial.print(AP_SSID);
        Serial.print(" at IP: ");
        Serial.println(WiFi.softAPIP());
        webServerManager.begin(); 
    } else {
        Serial.println("[ERROR] AP setup failed!");
        while (true) {
            delay(1000);
        }
    }
    Serial.println("[SETUP] Setup complete!");
}

void loop() {
    webServerManager.handleClient();
    motorController.update(); // Add call to motor controller update for smoothing
      // LED status indication based on system state
    static unsigned long lastLedUpdate = 0; // Initialize to 0 to allow immediate first update
    static bool ledState = true; // Start with LED on
    static bool firstRun = true; // Flag to handle first run
    unsigned long currentTime = millis();    // On first run, ensure LED is on and set proper timer
    if (firstRun) {
        digitalWrite(LED_PIN, HIGH);
        ledState = true;
        lastLedUpdate = currentTime;
        firstRun = false;
    }
    
    if (motorController.isCalibrated()) {
        // Calibrated: Solid LED (always on)
        if (!ledState) {
            digitalWrite(LED_PIN, HIGH);
            ledState = true;
        }
    } else {
        // Not calibrated: Slow blink (1Hz - on for 500ms, off for 500ms)
        if (currentTime - lastLedUpdate >= 500) {
            ledState = !ledState;
            digitalWrite(LED_PIN, ledState ? HIGH : LOW);
            lastLedUpdate = currentTime;
        }
    }
    
    // Serial.println("Serial Test: Pico W is alive in minimal mode!"); // Comment out for potentially better performance
    // delay(1000); // Comment out or significantly reduce for better server responsiveness
}
