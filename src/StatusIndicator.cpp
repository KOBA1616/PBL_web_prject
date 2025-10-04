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

/**
 * @brief New simplified update method using SystemState
 * 
 * This method delegates LED state calculation to SystemState,
 * making the code more maintainable and testable.
 */
void StatusIndicator::update(const SystemState& state) {
    updateBlinkStates();
    
    // Validate state consistency
    if (!state.isValidState()) {
        Serial.println("[LED] WARNING: Invalid system state detected!");
        Serial.println(state.getStateDescription().c_str());
    }
    
    // Delegate LED calculation to SystemState
    bool emergency_led, motor_led, comm_led;
    state.getLEDStates(emergency_led, motor_led, comm_led, 
                      blink_state_, fast_blink_state_);

    // Debug logging (every 5 seconds to avoid spam)
    static unsigned long last_led_log = 0;
    if (millis() - last_led_log > 5000) {
        Serial.println("[LED] ===== LED STATE DEBUG =====");
        Serial.printf("[LED] Connection: %d, Motor State: %d\n",
                     static_cast<int>(state.connection_status),
                     static_cast<int>(state.motor_state));
        Serial.printf("[LED] First Start Pending: %s, Emergency Recovery Pending: %s\n",
                     state.first_start_pending ? "true" : "false",
                     state.emergency_recovery_pending ? "true" : "false");
        Serial.printf("[LED] Calculated LED states:\n");
        Serial.printf("[LED]   Emergency LED: %s\n", emergency_led ? "ON" : "OFF");
        Serial.printf("[LED]   Motor LED: %s (blink_state=%s)\n", 
                     motor_led ? "ON/BLINK" : "OFF", blink_state_ ? "true" : "false");
        Serial.printf("[LED]   Comm LED: %s (blink_state=%s)\n", 
                     comm_led ? "ON/BLINK" : "OFF", blink_state_ ? "true" : "false");
        Serial.println("[LED] =================================");
        last_led_log = millis();
    }

    // Apply the final calculated states to the physical LEDs
    set_led(LED_RED_EMERGENCY_PIN_SI, emergency_led);
    set_led(LED_WHITE_MOTOR_PIN_SI, motor_led);
    set_led(LED_WHITE_COMM_PIN_SI, comm_led);
}

/**
 * @brief Legacy update method for backward compatibility (DEPRECATED)
 * 
 * This method creates a temporary SystemState and calls the new update method.
 * Use the SystemState version instead for better performance and clarity.
 */
void StatusIndicator::update(ConnectionStatus conn_status, MotorState motor_state, 
                            bool is_calibrating, bool is_calibrated, 
                            bool first_start_pending, bool http_accessed) {
    // Create temporary SystemState for backward compatibility
    SystemState temp_state;
    temp_state.connection_status = conn_status;
    temp_state.motor_state = motor_state;
    temp_state.is_calibrating = is_calibrating;
    temp_state.is_calibrated = is_calibrated;
    temp_state.first_start_pending = first_start_pending;
    temp_state.http_accessed = http_accessed;
    
    // Call the new method
    update(temp_state);
}