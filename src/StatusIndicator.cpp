#include "StatusIndicator.h"

StatusIndicator::StatusIndicator() {}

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

void StatusIndicator::update(ConnectionStatus conn_status, MotorState motor_state, bool is_calibrating) {
    unsigned long current_time = millis();

    // Update blink state every 500ms for slow blink
    if (current_time - last_blink_time_ > 500) {
        blink_state_ = !blink_state_;
        last_blink_time_ = current_time;
    }

    // Fast blink state for reconnecting
    bool fast_blink_state = (current_time / 150) % 2;

    // --- Red LED: Highest Priority ---
    bool is_emergency = (motor_state == MotorState::EMERGENCY_STOP);
    set_led(LED_RED_EMERGENCY_PIN_SI, is_emergency);

    // --- Communication LED ---
    if (is_emergency) {
        set_led(LED_WHITE_COMM_PIN_SI, false); // Turn off during emergency
    } else {
        switch (conn_status) {
            case ConnectionStatus::CONNECTED:
                set_led(LED_WHITE_COMM_PIN_SI, true); // Solid ON
                break;
            case ConnectionStatus::RECONNECTING:
                set_led(LED_WHITE_COMM_PIN_SI, fast_blink_state); // Fast blink
                break;
            case ConnectionStatus::DISCONNECTED:
            default:
                set_led(LED_WHITE_COMM_PIN_SI, blink_state_); // Slow blink
                break;
        }
    }

    // --- Motor LED ---
    if (is_emergency) {
        set_led(LED_WHITE_MOTOR_PIN_SI, false); // Turn off during emergency
    } else if (is_calibrating || (conn_status == ConnectionStatus::CONNECTED && motor_state == MotorState::STOPPED && !is_calibrating)) {
        // Blink during calibration, or when connected but stopped.
        set_led(LED_WHITE_MOTOR_PIN_SI, blink_state_);
    } else if (motor_state == MotorState::RUNNING || motor_state == MotorState::REDUCED_POWER) {
        set_led(LED_WHITE_MOTOR_PIN_SI, true); // Solid ON when running
    } else {
        set_led(LED_WHITE_MOTOR_PIN_SI, false); // Off otherwise
    }
}