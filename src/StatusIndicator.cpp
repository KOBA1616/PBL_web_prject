#include "StatusIndicator.h"

StatusIndicator::StatusIndicator() 
    : last_blink_time_(0), blink_state_(false), 
      last_fast_blink_time_(0), fast_blink_state_(false) {}

void StatusIndicator::begin() {
    pinMode(LED_WHITE_COMM_PIN_SI, OUTPUT);
    pinMode(LED_WHITE_MOTOR_PIN_SI, OUTPUT);
    pinMode(LED_RED_EMERGENCY_PIN_SI, OUTPUT);
    set_led(LED_WHITE_COMM_PIN_SI, false);
    set_led(LED_WHITE_MOTOR_PIN_SI, false);
    set_led(LED_RED_EMERGENCY_PIN_SI, false);
}

void StatusIndicator::set_led(int pin, bool on) {
    // Use PWM for white LEDs to reduce brightness, full brightness for red LED
    if (pin == LED_RED_EMERGENCY_PIN_SI) {
        digitalWrite(pin, on ? HIGH : LOW);
    } else {
        // White LEDs with PWM brightness control
        analogWrite(pin, on ? WHITE_LED_BRIGHTNESS : 0);
    }
}

// Update blink states based on timing
void StatusIndicator::updateBlinkStates() {
    unsigned long current_time = millis();

    // Update standard blink state with separate ON/OFF times
    unsigned long blink_elapsed = current_time - last_blink_time_;
    unsigned long blink_threshold = blink_state_ ? BLINK_ON_MS : BLINK_OFF_MS;
    if (blink_elapsed >= blink_threshold) {
        blink_state_ = !blink_state_;
        last_blink_time_ = current_time;
    }

    // Update fast blink state with separate ON/OFF times (ON longer than OFF)
    unsigned long fast_blink_elapsed = current_time - last_fast_blink_time_;
    unsigned long fast_blink_threshold = fast_blink_state_ ? FAST_BLINK_ON_MS : FAST_BLINK_OFF_MS;
    if (fast_blink_elapsed >= fast_blink_threshold) {
        fast_blink_state_ = !fast_blink_state_;
        last_fast_blink_time_ = current_time;
    }
}

// Calculate LED states based on system status
void StatusIndicator::calculateLEDStates(
    ConnectionStatus conn_status, MotorState motor_state,
    bool is_calibrating, bool is_calibrated, bool first_start_pending, bool http_accessed,
    bool& emergency_led, bool& motor_led, bool& comm_led) {
    
    // Initialize LED states
    emergency_led = false;
    motor_led = false;
    comm_led = false;

    // Priority 1: Calibration in progress
    if (is_calibrating) {
        motor_led = fast_blink_state_;  // Fast blink during calibration
        comm_led = true;
        emergency_led = false;
        return;
    }
    
    // Priority 2: Emergency stop active
    if (motor_state == MotorState::EMERGENCY_STOP) {
        emergency_led = true;
        motor_led = false;
        
        // Differentiate by emergency cause
        if (conn_status == ConnectionStatus::CONNECTION_LOST_PERMANENTLY) {
            comm_led = blink_state_; // Connection loss
        } else {
            comm_led = false; // Physical E-stop button
        }
        return;
    }
    
    // Priority 3: Normal operation
    emergency_led = false;

    switch (conn_status) {
        case ConnectionStatus::DISCONNECTED:
            // Check if calibrated and ready for operation
            if (is_calibrated) {
                comm_led = true;  // Solid ON when calibrated (system ready)
                
                // Special case: First START pending (right after calibration)
                if (first_start_pending) {
                    motor_led = true; // Solid ON: Ready for first START
                }
                // Check motor state for normal operation
                else if (motor_state == MotorState::RUNNING) {
                    motor_led = true; // Solid ON when running
                } else if (motor_state == MotorState::STOPPED) {
                    motor_led = blink_state_; // Blink when stopped (waiting for START)
                } else {
                    motor_led = blink_state_; // Default: blink
                }
            } else if (http_accessed) {
                // If HTTP accessed but not calibrated, turn on comm LED and blink motor LED
                comm_led = true;
                motor_led = blink_state_; // Blink when HTTP connected but not calibrated
            } else {
                comm_led = blink_state_;
                motor_led = false;
            }
            break;

        case ConnectionStatus::RECONNECTING:
            motor_led = blink_state_; // Slow blink (500ms) per spec
            comm_led = fast_blink_state_; // Fast blink (150ms) per spec
            break;

        case ConnectionStatus::CONNECTED:
            comm_led = true;
            
            // Special case: First START pending (right after calibration)
            if (first_start_pending) {
                motor_led = true; // Solid ON: Ready for first START
            }
            else if (motor_state == MotorState::RUNNING) {
                motor_led = true; // Solid ON when motors are running (after START button)
            } else if (motor_state == MotorState::REDUCED_POWER) {
                motor_led = blink_state_; // Slow blink (500ms) during reduced power
            } else if (motor_state == MotorState::STOPPED) {
                // STOPPED state (after STOP button or before START) - always blink
                motor_led = blink_state_; // Blink to indicate waiting for START button
            } else {
                // Fallback - should not reach here
                motor_led = blink_state_;
            }
            break;

        default:
            // Power on state - all LEDs OFF
            break;
    }
}

void StatusIndicator::update(ConnectionStatus conn_status, MotorState motor_state, 
                            bool is_calibrating, bool is_calibrated, bool first_start_pending, bool http_accessed) {
    updateBlinkStates();
    
    bool emergency_led, motor_led, comm_led;
    calculateLEDStates(conn_status, motor_state, is_calibrating, is_calibrated, first_start_pending, http_accessed,
                      emergency_led, motor_led, comm_led);

    // Apply the final calculated states to the physical LEDs
    set_led(LED_RED_EMERGENCY_PIN_SI, emergency_led);
    set_led(LED_WHITE_MOTOR_PIN_SI, motor_led);
    set_led(LED_WHITE_COMM_PIN_SI, comm_led);
}