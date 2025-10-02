#include "MotorController.h"
#include <Arduino.h> // For Serial, delay, map, constrain
#include <cmath>     // For sqrt, atan2

// Constructor
MotorController::MotorController(int left_motor_pin, int left_motor_reverse_pin, int right_motor_pin, int right_motor_reverse_pin, int led_pin)
    : left_motor_pin_(left_motor_pin), left_motor_reverse_pin_(left_motor_reverse_pin),
      right_motor_pin_(right_motor_pin), right_motor_reverse_pin_(right_motor_reverse_pin),
      led_pin_(led_pin) {
    // Call reset() to initialize all state variables
    reset();
}

// Attach servos and initialize state
void MotorController::attach() {
    pinMode(led_pin_, OUTPUT);
    digitalWrite(led_pin_, LOW);

    leftMotor_.attach(left_motor_pin_);
    leftMotorReverse_.attach(left_motor_reverse_pin_);
    rightMotor_.attach(right_motor_pin_);
    rightMotorReverse_.attach(right_motor_reverse_pin_);

    reset(); // Ensure a clean state on attach
    Serial.println("[MOTOR] Servos attached. Pulse signals will start when Start button is pressed.");
}

// Reset all motor controller states to default
void MotorController::reset() {
    motor_state_ = MotorState::STOPPED;
    led_mode_ = LedMode::OFF;
    calibrated_ = false;
    physical_emergency_stop_latched_ = false; // Reset the physical E-STOP latch.
    pulse_signals_started_ = false;
    isMotorActive_ = false;
    lastCommandTime_ = 0;
    lastNonZeroCommandTime_ = 0;

    // Reset pulse values to stop state
    targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    currentLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    currentRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    currentLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    currentRightReversePulse_ = REVERSE_SIGNAL_OFF_US;

    // Stop motors immediately if attached
    if (leftMotor_.attached()) {
        leftMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        rightMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    }
    digitalWrite(led_pin_, LOW);
    Serial.println("[MOTOR] All motor states have been reset.");
}

// Start sending pulse signals to ESCs
void MotorController::startPulseSignals() {
    if (!pulse_signals_started_) {
        leftMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        rightMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        pulse_signals_started_ = true;
        Serial.println("[MOTOR] Pulse signals started. ESCs set to standby.");
    }
}

// Calibrate ESCs
void MotorController::calibrateESCs(uint16_t max_pulse, uint16_t min_pulse, uint16_t neutral_pulse) {
    startPulseSignals();
    Serial.println("[MOTOR] Starting ESC calibration sequence...");
    setLedMode(LedMode::BLINK_SLOW);

    // Step 1: MAX pulse
    leftMotor_.writeMicroseconds(max_pulse);
    rightMotor_.writeMicroseconds(max_pulse);
    leftMotorReverse_.writeMicroseconds(max_pulse);
    rightMotorReverse_.writeMicroseconds(max_pulse);
    delay(2000);

    // Step 2: MIN pulse
    leftMotor_.writeMicroseconds(min_pulse);
    rightMotor_.writeMicroseconds(min_pulse);
    leftMotorReverse_.writeMicroseconds(min_pulse);
    rightMotorReverse_.writeMicroseconds(min_pulse);
    delay(3000);

    // Step 3: NEUTRAL pulse
    leftMotor_.writeMicroseconds(neutral_pulse);
    rightMotor_.writeMicroseconds(neutral_pulse);
    leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    delay(1000);

    Serial.println("[MOTOR] ESC calibration sequence complete.");
    calibrated_ = true;
    setMotorState(MotorState::STOPPED);
    setLedMode(LedMode::ON); // Solid ON after calibration is complete
}

// Drive motors based on joystick input
void MotorController::drive(float joystick_x, float joystick_y, float joystick_radius) {
    lastCommandTime_ = millis(); // Update command timestamp on any drive signal

    if (motor_state_ == MotorState::EMERGENCY_STOP || !calibrated_) {
        return; // Do not drive in emergency stop or if not calibrated
    }

    // In stopped state, a non-zero command will start the motors
    if (motor_state_ == MotorState::STOPPED && (abs(joystick_x) > 0.1 || abs(joystick_y) > 0.1)) {
        setMotorState(MotorState::RUNNING);
    }

    // Determine power multiplier based on state
    float power_multiplier = 1.0;
    if (motor_state_ == MotorState::REDUCED_POWER) {
        power_multiplier = 0.3; // 30% power during reconnection attempts
    } else if (motor_state_ != MotorState::RUNNING) {
        joystick_x = 0; // If not explicitly running or in reduced power, don't move
        joystick_y = 0;
    }

    // Normalization and power calculation logic
    float norm_y = constrain(joystick_y / joystick_radius, -1.0, 1.0);
    float norm_x = constrain(joystick_x / joystick_radius, -1.0, 1.0);

    float forward_power = -norm_y;
    float turn_power = norm_x;

    // New spot turn logic based on angle and magnitude
    float magnitude = sqrt(joystick_x * joystick_x + joystick_y * joystick_y);
    bool is_spot_turn = false;

    if (magnitude / joystick_radius > 0.70) { // Joystick is pushed over 70%
        float angle_rad = atan2(joystick_y, joystick_x);
        float angle_deg = angle_rad * 180.0 / PI; // Convert radians to degrees

        // Right turn zone: -22.5 to 22.5 degrees
        if (angle_deg > -22.5 && angle_deg < 22.5) {
            is_spot_turn = true;
        }
        // Left turn zone: 157.5 to 202.5 degrees (or abs(angle) > 157.5)
        else if (abs(angle_deg) > 157.5) {
            is_spot_turn = true;
        }
    }

    if (is_spot_turn) {
        forward_power = 0; // Cancel forward/backward movement for a pure spot turn
    }

    float left_power = constrain(forward_power - turn_power, -1.0, 1.0);
    float right_power = constrain(forward_power + turn_power, -1.0, 1.0);

    // Apply power multiplier
    left_power *= power_multiplier;
    right_power *= power_multiplier;

    // Set target pulses based on calculated power
    if (left_power >= 0) {
        targetLeftPulse_ = map(left_power * 100, 0, 100, DEFAULT_ESC_PULSE_NEUTRAL_US, DEFAULT_ESC_PULSE_FORWARD_HIGH_US);
        targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    } else {
        targetLeftPulse_ = map(abs(left_power) * 100, 0, 100, DEFAULT_ESC_PULSE_NEUTRAL_US, DEFAULT_ESC_PULSE_FORWARD_HIGH_US);
        targetLeftReversePulse_ = REVERSE_SIGNAL_ON_US;
    }

    if (right_power >= 0) {
        targetRightPulse_ = map(right_power * 100, 0, 100, DEFAULT_ESC_PULSE_NEUTRAL_US, DEFAULT_ESC_PULSE_FORWARD_HIGH_US);
        targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    } else {
        targetRightPulse_ = map(abs(right_power) * 100, 0, 100, DEFAULT_ESC_PULSE_NEUTRAL_US, DEFAULT_ESC_PULSE_FORWARD_HIGH_US);
        targetRightReversePulse_ = REVERSE_SIGNAL_ON_US;
    }
}

// Manual stop (safe stop)
void MotorController::stopMotors() {
    setMotorState(MotorState::STOPPED);
    setLedMode(LedMode::BLINK_SLOW);
}

// Emergency stop (immediate and locking)
void MotorController::emergencyStop() {
    physical_emergency_stop_latched_ = true; // Latch the physical E-STOP state.
    setMotorState(MotorState::EMERGENCY_STOP);
    Serial.println("[MOTOR] Emergency stop sequence initiated.");
}

// Clear emergency stop state without recalibrating
void MotorController::clearEmergencyStop() {
    if (motor_state_ == MotorState::EMERGENCY_STOP) {
        physical_emergency_stop_latched_ = false;
        setMotorState(MotorState::STOPPED);
        setLedMode(LedMode::BLINK_SLOW); // Go to blinking stop state
        Serial.println("[MOTOR] Emergency stop cleared. Motors are stopped.");
    }
}

// Update loop for smoothing and state checks
void MotorController::update() {
    if (!pulse_signals_started_) return;

    // --- LED Management ---
    static unsigned long last_blink_time = 0;
    unsigned long current_time = millis();
    if (led_mode_ == LedMode::BLINK_SLOW && (current_time - last_blink_time > 500)) {
        digitalWrite(led_pin_, !digitalRead(led_pin_));
        last_blink_time = current_time;
    }

    // Timeout check for joystick commands (not WebSocket connection)
    if (motor_state_ == MotorState::RUNNING && (current_time - lastCommandTime_ > COMMAND_TIMEOUT_MS)) {
        Serial.println("[MOTOR] Joystick command timeout. Stopping motors.");
        setMotorState(MotorState::STOPPED);
        setLedMode(LedMode::ON); // Solid ON on timeout
    }

    // Smoothing logic
    currentLeftPulse_ = (currentLeftPulse_ * 7 + targetLeftPulse_) / 8;
    currentRightPulse_ = (currentRightPulse_ * 7 + targetRightPulse_) / 8;
    currentLeftReversePulse_ = targetLeftReversePulse_; // Reverse signal changes instantly
    currentRightReversePulse_ = targetRightReversePulse_;

    // Write final values to servos
    leftMotor_.writeMicroseconds(currentLeftPulse_);
    rightMotor_.writeMicroseconds(currentRightPulse_);
    leftMotorReverse_.writeMicroseconds(currentLeftReversePulse_);
    rightMotorReverse_.writeMicroseconds(currentRightReversePulse_);
}


// --- State Management ---

bool MotorController::isCalibrated() {
    return calibrated_;
}

bool MotorController::isEmergencyStopped() const {
    return physical_emergency_stop_latched_;
}

MotorState MotorController::getMotorState() {
    return motor_state_;
}

void MotorController::resume() {
    setMotorState(MotorState::RUNNING);
    setLedMode(LedMode::ON);
}

void MotorController::setLedMode(LedMode new_mode) {
    if (led_mode_ == new_mode) return;
    led_mode_ = new_mode;

    switch (led_mode_) {
        case LedMode::ON:
            digitalWrite(led_pin_, HIGH);
            break;
        case LedMode::OFF:
            digitalWrite(led_pin_, LOW);
            break;
        case LedMode::BLINK_SLOW:
            // The update() loop will handle the blinking logic.
            break;
    }
}

void MotorController::setMotorState(MotorState new_state) {
    if (motor_state_ == new_state) return; // No change

    Serial.printf("[MOTOR] State changing from %d to %d\n", static_cast<int>(motor_state_), static_cast<int>(new_state));
    motor_state_ = new_state;

    switch (motor_state_) {
        case MotorState::STOPPED:
            targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
            targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
            targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
            targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
            isMotorActive_ = false;
            // Caller is now responsible for setting the LED mode for STOPPED state,
            // as it can be solid (timeout, post-cal) or blinking (user stop).
            break;
        case MotorState::EMERGENCY_STOP:
            targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
            targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
            targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
            targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
            isMotorActive_ = false;
            setLedMode(LedMode::OFF); // Off on emergency stop
            break;
        case MotorState::RUNNING:
        case MotorState::REDUCED_POWER:
            isMotorActive_ = true;
            setLedMode(LedMode::ON); // Solid ON when running
            // Target pulses will be set by drive()
            break;
    }
}