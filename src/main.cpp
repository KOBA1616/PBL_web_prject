#include <Arduino.h>
#include <WiFi.h>
#include "MotorController.h"
#include "WebServerManager.h"
#include "WebSocketManager.h"
#include "StatusIndicator.h"
#include "SystemState.h"

const char *AP_SSID = "PBL_server";
const char *AP_PASSWORD = "PBL_pass";

// GPIO definitions
const int LEFT_MOTOR_PIN = 18;
const int LEFT_MOTOR_reverse_PIN = 19;
const int RIGHT_MOTOR_PIN = 20;
const int RIGHT_MOTOR_reverse_PIN = 21;
const int EMERGENCY_STOP_PIN = 22;

// Create instances of all our classes
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN);
WebServerManager webServerManager(motorController);
WebSocketManager webSocketManager(motorController);
StatusIndicator statusIndicator; // New centralized status indicator

// Centralized system state
SystemState systemState;

void setup() {
    WiFi.mode(WIFI_AP);
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    bool ap_started = WiFi.softAP(AP_SSID, AP_PASSWORD);

    Serial.begin(115200);
    while (!Serial && millis() < 5000);
    Serial.println("Booting WebSocket Version...");

    if (ap_started) {
        Serial.print("AP Started Successfully. IP Address: ");
        Serial.println(WiFi.softAPIP());

        statusIndicator.begin(); // Initialize all LEDs
        pinMode(EMERGENCY_STOP_PIN, INPUT_PULLUP);

        motorController.attach();
        webServerManager.begin();
        webSocketManager.begin();
        
        // Link WebSocket manager to WebServer for state checking
        webServerManager.setWebSocketManager(&webSocketManager);

        Serial.println("Setup complete. All systems initialized.");

    } else {
        Serial.println("FATAL: AP setup failed! System halted.");
        pinMode(StatusIndicator::LED_RED_EMERGENCY_PIN_SI, OUTPUT); // Use constant from StatusIndicator
        while (true) {
            digitalWrite(StatusIndicator::LED_RED_EMERGENCY_PIN_SI, !digitalRead(StatusIndicator::LED_RED_EMERGENCY_PIN_SI));
            delay(200);
        }
    }
}

void checkEmergencyStop() {
    // Check physical button state
    if (digitalRead(EMERGENCY_STOP_PIN) == LOW && !systemState.physical_emergency_latched) {
        Serial.println("[MAIN] Physical emergency stop button pressed!");
        Serial.println("[MAIN] Triggering physical emergency stop on MotorController");
        
        motorController.physicalEmergencyStop(); // Use physical-specific method
        webSocketManager.broadcastEmergencyStop("物理ボタンによる緊急停止が作動しました。");
        
        // SystemState will be updated in loop() by reading from MotorController
    }
}

void loop() {
    webServerManager.handleClient();
    webSocketManager.loop();
    checkEmergencyStop();
    motorController.update();

    // ========== Centralized System State Management ==========
    // Collect state from all components into unified SystemState
    systemState.connection_status = webSocketManager.getConnectionStatus();
    systemState.motor_state = motorController.getMotorState();
    systemState.is_calibrating = motorController.isCalibrating();
    systemState.is_calibrated = motorController.isCalibrated();
    systemState.first_start_pending = motorController.isFirstStartPending();
    systemState.http_accessed = webServerManager.hasHttpAccess();
    systemState.physical_emergency_latched = motorController.isPhysicalEmergencyLatched();
    systemState.emergency_recovery_pending = motorController.isEmergencyRecoveryPending(); // NEW
    systemState.last_command_time = millis();
    
    // Note: Connection-related fields (controller_num, controller_active, 
    //       reconnection_attempts, reconnection_start_time) are managed internally 
    //       by WebSocketManager and would require API changes to expose them.
    //       For now, these fields in systemState remain at default values.
    
    // Validate state consistency (optional, can be disabled for performance)
    static unsigned long last_validation_time = 0;
    if (millis() - last_validation_time > 5000) {  // Check every 5 seconds
        if (!systemState.isValidState()) {
            Serial.println("[MAIN] ===== WARNING: Invalid system state detected! =====");
            Serial.println(systemState.getStateDescription().c_str());
        }
        
        // Debug: Log current state for LED troubleshooting
        Serial.println("[MAIN] ===== SYSTEM STATE DEBUG =====");
        Serial.printf("[MAIN] Connection: %d (0=DISC, 1=CONN, 2=RECON, 3=LOST)\n",
                     static_cast<int>(systemState.connection_status));
        Serial.printf("[MAIN] Motor State: %d (0=STOPPED, 1=RUNNING, 2=REDUCED, 3=ESTOP)\n",
                     static_cast<int>(systemState.motor_state));
        Serial.printf("[MAIN] First Start Pending: %s\n",
                     systemState.first_start_pending ? "true" : "false");
        Serial.printf("[MAIN] Emergency Recovery Pending: %s\n",
                     systemState.emergency_recovery_pending ? "true" : "false");
        Serial.printf("[MAIN] Calibrated: %s\n",
                     systemState.is_calibrated ? "true" : "false");
        
        // Calculate expected LED state
        if (systemState.is_calibrating) {
            Serial.println("[MAIN] Expected LED: Motor=FAST_BLINK (calibrating)");
        } else if (systemState.motor_state == MotorState::EMERGENCY_STOP) {
            Serial.println("[MAIN] ===== EMERGENCY STOP STATE =====");
            Serial.printf("[MAIN] Physical emergency latched: %s\n", 
                         systemState.physical_emergency_latched ? "true" : "false");
            Serial.println("[MAIN] Expected LED:");
            if (systemState.connection_status == ConnectionStatus::CONNECTION_LOST_PERMANENTLY) {
                Serial.println("[MAIN]   - Emergency LED: ON");
                Serial.println("[MAIN]   - Comm LED: BLINKING");
            } else {
                Serial.println("[MAIN]   - Emergency LED: ON");
                Serial.println("[MAIN]   - Comm LED: OFF");
            }
        } else if (systemState.connection_status == ConnectionStatus::CONNECTED) {
            if (systemState.first_start_pending || systemState.motor_state == MotorState::RUNNING) {
                Serial.println("[MAIN] Expected LED: Motor=ON (solid)");
                if (systemState.first_start_pending) {
                    Serial.println("[MAIN]   Reason: first_start_pending=true");
                } else {
                    Serial.println("[MAIN]   Reason: motor_state=RUNNING");
                }
            } else {
                Serial.println("[MAIN] Expected LED: Motor=BLINKING");
                Serial.println("[MAIN]   Reason: motor_state=STOPPED, first_start_pending=false");
            }
        }
        Serial.println("[MAIN] ===================================");
        
        last_validation_time = millis();
    }

    // Update status indicator with unified state
    statusIndicator.update(systemState);
}
