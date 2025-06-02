// File: main.cpp
#include <Arduino.h>
#include <WiFi.h>        // For Pico W WiFi
#include "MotorController.h" // Include the MotorController header
// #include <LittleFS.h>    // For reading HTML file from filesystem (used by WebServerManager)
#include "WebServerManager.h" // Include the new WebServerManager header
#include "Logger.h"           // Include the new Logger header

const char *AP_SSID = "PBL_server";
const char *AP_PASSWORD = "PBL_pass";

// GPIO definitions for motors (passed to MotorController)
const int LEFT_MOTOR_PIN = 0;
const int RIGHT_MOTOR_PIN = 1;

// Create Logger instance (global or passed around)
// For simplicity, let's make it global here, targeting Serial
Logger logger(Serial, Logger::LOG_LEVEL_INFO); // Default to INFO level

// Create MotorController instance
MotorController motorController(LEFT_MOTOR_PIN, RIGHT_MOTOR_PIN, logger); // Pass logger

// Create WebServerManager instance, passing the motorController
// WebServerManager webServerManager(motorController); // Will need to pass logger too
WebServerManager webServerManager(motorController, logger); // Updated constructor

void setup() {
    Serial.begin(115200);
    // シリアルポートが開くまで少し待つ (特にネイティブUSBの場合)
    while (!Serial && millis() < 5000) {
        delay(100);
    }
    Serial.println("Serial Test: Setup complete. Minimal functions.");

    logger.logSystemBooting();
    // logger.logLittleFSInit();
    
    // if (!LittleFS.begin()) {
    //     logger.logLittleFSMountResult(false);
    //     while (true) { delay(1000); }
    // }
    // logger.logLittleFSMountResult(true);

    // Optional: Check if index.html exists for debugging during setup
    // This check can also be part of WebServerManager or done here for early diagnostics
    // bool indexExists = LittleFS.exists("/index.html");
    // if (indexExists) {
    //     File f = LittleFS.open("/index.html", "r");
    //     if (f) {
    //         logger.logIndexFileStatus(true, true, f.size());
    //         f.close();
    //     } else {
    //         logger.logIndexFileStatus(true, false);
    //     }
    // } else {
    //     logger.logIndexFileStatus(false, false);
    // }

    logger.logMotorControllerInit();
    motorController.attach(); // Attach should also use logger if it has messages
    // motorController.calibrateESCs(); // Calibration moved to start command

    logger.logAPInit();
    WiFi.mode(WIFI_AP);
    if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
        logger.logAPStatus(true, AP_SSID, WiFi.softAPIP().toString().c_str());
        webServerManager.begin(); 
    } else {
        logger.logAPStatus(false);
        while (true) {
            delay(1000);
        }
    }
    logger.logSetupComplete();
}

void loop() {
    webServerManager.handleClient();
    motorController.update(); // Add call to motor controller update for smoothing
    // Serial.println("Serial Test: Pico W is alive in minimal mode!"); // Comment out for potentially better performance
    // delay(1000); // Comment out or significantly reduce for better server responsiveness
    delay(10); // Optional: small delay to prevent tight loop if necessary, but often not needed
}
