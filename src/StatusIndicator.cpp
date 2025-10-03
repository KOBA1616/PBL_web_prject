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
    digitalWrite(pin, on ? HIGH : LOW);
}

// Update blink states based on timing
void StatusIndicator::updateBlinkStates() {
    unsigned long current_time = millis();

    // Update standard blink state (500ms cycle)
    if (current_time - last_blink_time_ > BLINK_INTERVAL_MS) {
        blink_state_ = !blink_state_;
        last_blink_time_ = current_time;
    }

    // Update fast blink state (150ms cycle for calibration and reconnecting)
    if (current_time - last_fast_blink_time_ > FAST_BLINK_INTERVAL_MS) {
        fast_blink_state_ = !fast_blink_state_;
        last_fast_blink_time_ = current_time;
    }
}

// Calculate LED states based on system status
void StatusIndicator::calculateLEDStates(
    ConnectionStatus conn_status, MotorState motor_state,
    bool is_calibrating, bool is_calibrated, bool http_accessed,
    bool& emergency_led, bool& motor_led, bool& comm_led) {
    
    // Initialize LED states
    emergency_led = false;
    motor_led = false;
    comm_led = false;

    // Priority 1: Calibration in progress
    if (is_calibrating) {
        motor_led = fast_blink_state_;  // Fast blink (150ms) during calibration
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
            // If HTTP accessed, turn on comm LED and start motor LED blinking
            if (http_accessed) {
                comm_led = true;
                motor_led = blink_state_; // Blink when HTTP connected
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
            
            if (motor_state == MotorState::RUNNING) {
                motor_led = true; // Solid ON when motors are running (immediately controllable)
            } else if (motor_state == MotorState::REDUCED_POWER) {
                motor_led = blink_state_; // Slow blink (500ms) during reduced power
            } else {
                // STOPPED or other states: blink regardless of calibration status
                // Motor LED ON only when RUNNING (user can immediately control motors)
                motor_led = blink_state_; // Blink when not immediately controllable
            }
            break;

        default:
            // Power on state - all LEDs OFF
            break;
    }
}

void StatusIndicator::update(ConnectionStatus conn_status, MotorState motor_state, 
                            bool is_calibrating, bool is_calibrated, bool http_accessed) {
    updateBlinkStates();
    
    bool emergency_led, motor_led, comm_led;
    calculateLEDStates(conn_status, motor_state, is_calibrating, is_calibrated, http_accessed,
                      emergency_led, motor_led, comm_led);

    // Apply the final calculated states to the physical LEDs
    set_led(LED_RED_EMERGENCY_PIN_SI, emergency_led);
    set_led(LED_WHITE_MOTOR_PIN_SI, motor_led);
    set_led(LED_WHITE_COMM_PIN_SI, comm_led);
}