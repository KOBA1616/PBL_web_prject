#include "StatusIndicator.h"

StatusIndicator::StatusIndicator() : last_blink_time_(0), blink_state_(false) {}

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

    // Update standard blink state (500ms cycle)
    if (current_time - last_blink_time_ > 500) {
        blink_state_ = !blink_state_;
        last_blink_time_ = current_time;
    }

    // Update fast blink state (100ms cycle)
    if (current_time - last_fast_blink_time_ > 100) {
        fast_blink_state_ = !fast_blink_state_;
        last_fast_blink_time_ = current_time;
    }

    // Define LED states, defaulting to OFF
    bool emergency_led = false;
    bool motor_led = false;
    bool comm_led = false;

    // Highest priority: Calibration state overrides all others for the motor LED.
    if (is_calibrating) {
        motor_led = fast_blink_state_; // Fast blink during calibration
        comm_led = true;              // Assume comm is connected if calibration is happening
        emergency_led = false;
    }
    // Second priority: Emergency states
    else if (motor_state == MotorState::EMERGENCY_STOP) {
        emergency_led = true; // Red LED is always ON in any E-STOP.
        motor_led = false;    // Motor LED is always OFF in any E-STOP.

        // Differentiate LED pattern based on the cause of the E-STOP.
        if (conn_status == ConnectionStatus::CONNECTION_LOST_PERMANENTLY) {
            // State: 通信途絶時 (Connection Loss)
            comm_led = blink_state_; // Comm LED blinks for permanent connection loss.
        } else {
            // State: 物理緊急ボタン押下時 (Physical E-Stop Button)
            comm_led = false; // Comm LED is OFF for a physical button E-stop.
        }
    }
    // If not in an emergency or calibration, determine LED status based on connection and motor state.
    else {
        emergency_led = false; // Red LED is off when there is no emergency.

        switch (conn_status) {
            case ConnectionStatus::DISCONNECTED:
                // State: サーバー準備中 (Server ready, no client connected)
                motor_led = false;
                comm_led = blink_state_;
                break;

            case ConnectionStatus::RECONNECTING:
                // This is a transient state. We'll use the same pattern as DISCONNECTED
                // to indicate a loss of stable communication.
                motor_led = false;
                comm_led = blink_state_;
                break;

            case ConnectionStatus::CONNECTED:
                comm_led = true; // Comm LED is solid ON when a client is connected.

                if (motor_state == MotorState::RUNNING) {
                    // States: web_startボタン押下時, スティック操作時 (Motor is active)
                    motor_led = true; // Motor LED is solid ON.
                } else { // motor_state is STOPPED, etc.
                    // States: サーバー接続完了, web_STOPボタン押下時 (Connected but motor is idle)
                    motor_led = blink_state_; // Motor LED blinks.
                }
                break;

            default:
                // State: 電源投入時 (Power on, initial state)
                // All LEDs remain OFF.
                break;
        }
    }

    // Apply the final calculated states to the physical LEDs.
    set_led(LED_RED_EMERGENCY_PIN_SI, emergency_led);
    set_led(LED_WHITE_MOTOR_PIN_SI, motor_led);
    set_led(LED_WHITE_COMM_PIN_SI, comm_led);
}