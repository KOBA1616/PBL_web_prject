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

// Emergency stop button debouncing
unsigned long lastEmergencyButtonTime = 0;
int lastEmergencyButtonState = HIGH;
const unsigned long DEBOUNCE_DELAY_MS = 50; // 50ms debounce time

void setup() {
    WiFi.mode(WIFI_AP);
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    bool ap_started = WiFi.softAP(AP_SSID, AP_PASSWORD);

    if (ap_started) {
        statusIndicator.begin(); // Initialize all LEDs
        pinMode(EMERGENCY_STOP_PIN, INPUT_PULLUP);

        webServerManager.begin();
        webSocketManager.begin();
        
        // Link WebSocket manager to WebServer for state checking
        webServerManager.setWebSocketManager(&webSocketManager);

    } else {
        pinMode(StatusIndicator::LED_RED_EMERGENCY_PIN_SI, OUTPUT); // Use constant from StatusIndicator
        while (true) {
            digitalWrite(StatusIndicator::LED_RED_EMERGENCY_PIN_SI, !digitalRead(StatusIndicator::LED_RED_EMERGENCY_PIN_SI));
            delay(200);
        }
    }
}

void checkEmergencyStop() {
    // Read current button state
    int currentButtonState = digitalRead(EMERGENCY_STOP_PIN);
    unsigned long currentTime = millis();
    
    // Debouncing: Check if enough time has passed since last state change
    if ((currentTime - lastEmergencyButtonTime) > DEBOUNCE_DELAY_MS) {
        // Check for falling edge (button press): HIGH -> LOW transition
        if (lastEmergencyButtonState == HIGH && currentButtonState == LOW) {
            // Only trigger if not already latched
            if (!systemState.physical_emergency_latched) {
                motorController.physicalEmergencyStop();
                webSocketManager.broadcastEmergencyStop("物理ボタンによる緊急停止が作動しました。");
            }
            lastEmergencyButtonTime = currentTime;
        }
        
        // Update last button state
        if (lastEmergencyButtonState != currentButtonState) {
            lastEmergencyButtonState = currentButtonState;
            lastEmergencyButtonTime = currentTime;
        }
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
    
    // Update status indicator with unified state
    statusIndicator.update(systemState);
}
