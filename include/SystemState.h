#ifndef SYSTEM_STATE_H
#define SYSTEM_STATE_H

#include <Arduino.h>

// Enum definitions
enum class ConnectionStatus {
    DISCONNECTED,
    CONNECTED,
    RECONNECTING,
    CONNECTION_LOST_PERMANENTLY
};

enum class MotorState {
    STOPPED = 0,
    RUNNING = 1,
    REDUCED_POWER = 2,
    EMERGENCY_STOP = 3
};

/**
 * @brief Unified system state structure
 * 
 * This structure consolidates all system state flags into a single, 
 * coherent unit with built-in validation and helper methods.
 * 
 * Benefits:
 * - Improved readability: All state in one place
 * - Bug prevention: isValidState() detects inconsistencies
 * - Maintainability: State transitions centralized
 * - Testability: Easy to mock and test
 */
struct SystemState {
    // ========== Connection State ==========
    ConnectionStatus connection_status;
    uint8_t controller_num;
    bool controller_active;
    int reconnection_attempts;
    unsigned long reconnection_start_time;
    
    // ========== Motor State ==========
    MotorState motor_state;
    bool is_calibrating;
    bool is_calibrated;
    bool first_start_pending;
    bool physical_emergency_latched;
    bool emergency_recovery_pending; // NEW: True after emergency stop, requires first START to clear
    
    // ========== UI State ==========
    bool http_accessed;
    unsigned long last_command_time;
    
    /**
     * @brief Constructor with default values
     */
    SystemState() 
        : connection_status(ConnectionStatus::DISCONNECTED),
          controller_num(255),
          controller_active(false),
          reconnection_attempts(0),
          reconnection_start_time(0),
          motor_state(MotorState::STOPPED),
          is_calibrating(false),
          is_calibrated(false),
          first_start_pending(false),
          physical_emergency_latched(false),
          emergency_recovery_pending(false), // NEW: Initialize to false
          http_accessed(false),
          last_command_time(0) {}
    
    /**
     * @brief Validate state consistency
     * @return true if state is valid, false if inconsistent
     */
    bool isValidState() const {
        // Emergency stop overrides everything
        if (motor_state == MotorState::EMERGENCY_STOP) {
            return connection_status == ConnectionStatus::CONNECTION_LOST_PERMANENTLY 
                   || physical_emergency_latched;
        }
        
        // Reduced power only during reconnection
        if (motor_state == MotorState::REDUCED_POWER) {
            return connection_status == ConnectionStatus::RECONNECTING;
        }
        
        // Note: RUNNING with DISCONNECTED is temporarily allowed during state transitions
        // This can occur when:
        // 1. Connection drops while motors are running
        // 2. Joystick timeout triggers motor stop
        // 3. A few milliseconds of DISC+RUN state before motor state updates
        // This is a transient state and will resolve quickly, so we don't flag it as invalid
        
        return true;
    }
    
    /**
     * @brief Start reconnection sequence
     * @param current_time Current timestamp from millis()
     */
    void startReconnection(unsigned long current_time) {
        connection_status = ConnectionStatus::RECONNECTING;
        reconnection_attempts = 0;
        reconnection_start_time = current_time;
        motor_state = MotorState::REDUCED_POWER;
        
        Serial.println("[SystemState] Reconnection sequence started");
        Serial.printf("[SystemState] Timer started at %lu ms\n", current_time);
    }
    
    /**
     * @brief Handle reconnection failure (timeout)
     */
    void failReconnection() {
        connection_status = ConnectionStatus::CONNECTION_LOST_PERMANENTLY;
        motor_state = MotorState::EMERGENCY_STOP;
        controller_active = false;
        controller_num = 255;
        
        Serial.println("[SystemState] ===== RECONNECTION FAILED =====");
        Serial.println("[SystemState] Emergency stop triggered by timeout");
    }
    
    /**
     * @brief Handle successful reconnection
     */
    void successReconnection() {
        connection_status = ConnectionStatus::CONNECTED;
        reconnection_attempts = 0;
        reconnection_start_time = 0;
        motor_state = MotorState::STOPPED; // Require START to resume
        
        Serial.println("[SystemState] Reconnection successful");
        Serial.println("[SystemState] Motor state set to STOPPED (awaiting START)");
    }
    
    /**
     * @brief Handle client disconnection
     */
    void disconnect() {
        connection_status = ConnectionStatus::DISCONNECTED;
        controller_active = false;
        controller_num = 255;
        motor_state = MotorState::STOPPED;
        
        Serial.println("[SystemState] All clients disconnected");
    }
    
    /**
     * @brief Calculate LED states based on system state
     * 
     * This method encapsulates LED logic within the state structure,
     * making it easier to test and maintain.
     * 
     * @param emergency_led Output: Emergency LED state
     * @param motor_led Output: Motor LED state
     * @param comm_led Output: Communication LED state
     * @param blink_state Current blink state (500ms)
     * @param fast_blink_state Current fast blink state (300ms/200ms)
     */
    void getLEDStates(bool& emergency_led, bool& motor_led, bool& comm_led,
                     bool blink_state, bool fast_blink_state) const {
        emergency_led = false;
        motor_led = false;
        comm_led = false;
        
        // Priority 1: Calibration in progress
        if (is_calibrating) {
            comm_led = true;
            motor_led = fast_blink_state;
            return;
        }
        
        // Priority 2: Emergency stop (includes emergency_recovery_pending)
        if (motor_state == MotorState::EMERGENCY_STOP || emergency_recovery_pending) {
            // RED LED: Solid ON during emergency, BLINK after cleared (recovery pending)
            if (motor_state == MotorState::EMERGENCY_STOP) {
                emergency_led = true; // Solid ON during active emergency stop
            } else if (emergency_recovery_pending) {
                emergency_led = blink_state; // BLINK after emergency stop is cleared
            }
            
            // Blink comm LED if connection loss, solid OFF if physical button
            comm_led = (connection_status == ConnectionStatus::CONNECTION_LOST_PERMANENTLY) 
                      ? blink_state : false;
            
            // Motor LED OFF during emergency or recovery wait
            motor_led = false;
            return;
        }
        
        // Priority 3: Normal operation
        switch (connection_status) {
            case ConnectionStatus::DISCONNECTED:
                comm_led = is_calibrated ? true : blink_state;
                if (http_accessed && !is_calibrated) {
                    comm_led = true;
                    motor_led = blink_state;
                } else if (is_calibrated) {
                    // Motor LED: RUNNING only = ON, others = blink
                    // After calibration (first_start_pending), keep blinking until 2nd START
                    motor_led = (motor_state == MotorState::RUNNING) ? true : blink_state;
                }
                break;
                
            case ConnectionStatus::RECONNECTING:
                comm_led = fast_blink_state;  // Fast blink during reconnection
                motor_led = blink_state;       // Slow blink (reduced power)
                break;
                
            case ConnectionStatus::CONNECTED:
                comm_led = true;
                // Motor LED ON (solid) ONLY when RUNNING
                // first_start_pending (post-calibration) = blink (waiting for 2nd START)
                // STOPPED state = blink
                if (motor_state == MotorState::RUNNING) {
                    motor_led = true;  // Solid ON - motors operational
                } else {
                    motor_led = blink_state;  // Blink when stopped or waiting for 2nd START
                }
                break;
                
            default:
                // Power on state - all LEDs OFF
                break;
        }
    }
    
    /**
     * @brief Get human-readable state description for debugging
     */
    String getStateDescription() const {
        String desc = "SystemState: ";
        desc += "Conn=";
        switch(connection_status) {
            case ConnectionStatus::DISCONNECTED: desc += "DISC"; break;
            case ConnectionStatus::CONNECTED: desc += "CONN"; break;
            case ConnectionStatus::RECONNECTING: desc += "RECON"; break;
            case ConnectionStatus::CONNECTION_LOST_PERMANENTLY: desc += "LOST"; break;
        }
        desc += " Motor=";
        switch(motor_state) {
            case MotorState::STOPPED: desc += "STOP"; break;
            case MotorState::RUNNING: desc += "RUN"; break;
            case MotorState::REDUCED_POWER: desc += "REDUC"; break;
            case MotorState::EMERGENCY_STOP: desc += "ESTOP"; break;
        }
        desc += " Cal=" + String(is_calibrated ? "Y" : "N");
        desc += " Ctrl=" + String(controller_active ? "Y" : "N");
        return desc;
    }
};

#endif // SYSTEM_STATE_H
