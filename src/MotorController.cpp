#include "MotorController.h"
#include <Arduino.h> // For delay, map, constrain
#include <cmath>     // For sqrt, atan2

// Constructor
MotorController::MotorController(int left_motor_pin, int left_motor_reverse_pin, int right_motor_pin, int right_motor_reverse_pin)
    : left_motor_pin_(left_motor_pin), left_motor_reverse_pin_(left_motor_reverse_pin),
      right_motor_pin_(right_motor_pin), right_motor_reverse_pin_(right_motor_reverse_pin) {
    reset();
}

// Attach servos and initialize state
void MotorController::attach() {
    leftMotor_.attach(left_motor_pin_);
    leftMotorReverse_.attach(left_motor_reverse_pin_);
    rightMotor_.attach(right_motor_pin_);
    rightMotorReverse_.attach(right_motor_reverse_pin_);
    reset();
}

// Reset all motor controller states to default
void MotorController::reset() {
    motor_state_ = MotorState::STOPPED;
    calibrated_ = false;
    is_calibrating_ = false;
    first_start_pending_ = false; // Will be set to true after calibration
    physical_emergency_stop_latched_ = false;
    emergency_recovery_pending_ = false; // NEW: Reset emergency recovery flag
    pulse_signals_started_ = false;
    lastCommandTime_ = 0;
    lastSmoothingTime_ = millis();

    targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    currentLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    currentRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    currentLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    currentRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    
    is_decaying_ = false;
    decay_start_time_ = 0;
    decay_start_left_pulse_ = DEFAULT_ESC_PULSE_STOP_US;
    decay_start_right_pulse_ = DEFAULT_ESC_PULSE_STOP_US;
    decay_start_left_reverse_pulse_ = REVERSE_SIGNAL_OFF_US;
    decay_start_right_reverse_pulse_ = REVERSE_SIGNAL_OFF_US;

    // Reset calibration state
    calibration_step_ = CalibrationStep::IDLE;
    calibration_step_start_time_ = 0;
    calibration_max_pulse_ = 0;
    calibration_min_pulse_ = 0;
    calibration_neutral_pulse_ = 0;

    if (leftMotor_.attached()) {
        leftMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        rightMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    }
}

// Start sending pulse signals to ESCs
void MotorController::startPulseSignals() {
    // Guard: Only start pulse signals if motors are attached
    if (!leftMotor_.attached()) {
        return;
    }
    
    if (!pulse_signals_started_) {
        leftMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        rightMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        pulse_signals_started_ = true;
    }
}

// Calibrate ESCs (Non-blocking version)
void MotorController::calibrateESCs(uint16_t max_pulse, uint16_t min_pulse, uint16_t neutral_pulse) {
    // Guard: Only allow calibration once per power cycle. If already calibrated, do nothing.
    if (calibrated_) {
        return;
    }
    
    // Guard: Motors must be attached before calibration
    if (!leftMotor_.attached()) {
        return;
    }
    
    // Guard: Don't start calibration if already in progress
    if (is_calibrating_) {
        return;
    }
    
    startPulseSignals();
    
    // Initialize calibration state
    is_calibrating_ = true;
    calibration_step_ = CalibrationStep::MAX_PULSE;
    calibration_step_start_time_ = millis();
    calibration_max_pulse_ = max_pulse;
    calibration_min_pulse_ = min_pulse;
    calibration_neutral_pulse_ = neutral_pulse;
    
    // Prepare LED pin for calibration indicator
    const int MOTOR_LED_PIN = 8;  // StatusIndicator::LED_WHITE_MOTOR_PIN_SI
    pinMode(MOTOR_LED_PIN, OUTPUT);
    
    // Start with max pulse
    leftMotor_.writeMicroseconds(max_pulse);
    rightMotor_.writeMicroseconds(max_pulse);
    leftMotorReverse_.writeMicroseconds(max_pulse);
    rightMotorReverse_.writeMicroseconds(max_pulse);
}

// Drive motors based on joystick input
void MotorController::drive(float joystick_x, float joystick_y, float joystick_radius, const char* zone) {
    lastCommandTime_ = millis(); // Update command timestamp on any drive signal

    // Block joystick input in emergency stop or if not calibrated
    if (motor_state_ == MotorState::EMERGENCY_STOP || !calibrated_) {
        return; // Do not drive in emergency stop or if not calibrated
    }

    // Determine power multiplier based on motor state
    float power_multiplier = 1.0;
    if (motor_state_ == MotorState::REDUCED_POWER) {
        power_multiplier = 0.3; // 30% power during reconnection
    } else if (motor_state_ != MotorState::RUNNING) {
        // STOPPED state: Ignore joystick input by zeroing coordinates
        // This prevents "Forward", "Backward" status display in UI
        // User must press START button to transition to RUNNING state
        joystick_x = 0;
        joystick_y = 0;
    }

    // Normalize joystick input to -1.0 to 1.0 range
    float norm_x = constrain(joystick_x / joystick_radius, -1.0, 1.0);
    float norm_y = constrain(joystick_y / joystick_radius, -1.0, 1.0);
    float distance = sqrt(norm_x * norm_x + norm_y * norm_y);
    
    // Apply deadzone - stop motors if joystick is near center
    const float DEADZONE_THRESHOLD = 0.15;
    if (distance < DEADZONE_THRESHOLD) {
        targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
        targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
        return;
    }

    float forward_power = 0;
    float turn_power = 0;

    // Calculate motor power based on zone
    if (zone != nullptr && strlen(zone) > 0) {
        // Adjust distance to exclude deadzone
        float adjusted_distance = (distance - DEADZONE_THRESHOLD) / (1.0 - DEADZONE_THRESHOLD);
        adjusted_distance = constrain(adjusted_distance, 0.0, 1.0);
        
        // Map zone to motor control
        if (strcmp(zone, "forward") == 0) {
            forward_power = adjusted_distance;
            turn_power = 0;
        } else if (strcmp(zone, "backward") == 0) {
            forward_power = -adjusted_distance;
            turn_power = 0;
        } else if (strcmp(zone, "left") == 0) {
            // Left turn (counter-clockwise): left motor backward, right motor forward
            forward_power = 0;
            turn_power = adjusted_distance; // Positive turn_power for left turn
        } else if (strcmp(zone, "right") == 0) {
            // Right turn (clockwise): left motor forward, right motor backward
            forward_power = 0;
            turn_power = -adjusted_distance; // Negative turn_power for right turn
        }
    } else {
        // No zone provided - calculate direction from joystick coordinates
        // Adjust distance to exclude deadzone
        float adjusted_distance = (distance - DEADZONE_THRESHOLD) / (1.0 - DEADZONE_THRESHOLD);
        adjusted_distance = constrain(adjusted_distance, 0.0, 1.0);
        
        // Determine primary direction based on angle
        // Forward/Backward is primarily controlled by Y axis
        // Left/Right is primarily controlled by X axis
        forward_power = -norm_y * adjusted_distance; // Y is inverted (positive Y = forward)
        turn_power = norm_x * adjusted_distance;     // Positive X = turn right
    }

    // Calculate individual motor power
    // Forward/Backward: both motors same direction
    // Turning: motors opposite directions
    float left_power = constrain(forward_power - turn_power, -1.0, 1.0);
    float right_power = constrain(forward_power + turn_power, -1.0, 1.0);

    // Apply power multiplier (for reduced power mode)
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
// Transitions to STOPPED state - joystick input will be ignored
// Press START button to transition to RUNNING state and enable joystick control
void MotorController::stopMotors() {
    // Clear first_start_pending when user presses STOP
    // This ensures Motor LED will blink after calibration->STOP
    if (first_start_pending_) {
        first_start_pending_ = false;
    }
    
    setMotorState(MotorState::STOPPED);
}

// Emergency stop: decay stop over 1 second (for communication loss)
void MotorController::emergencyStop() {
    // Start decay process
    is_decaying_ = true;
    decay_start_time_ = millis();
    
    // Store current pulse values as decay start point
    decay_start_left_pulse_ = currentLeftPulse_;
    decay_start_right_pulse_ = currentRightPulse_;
    decay_start_left_reverse_pulse_ = currentLeftReversePulse_;
    decay_start_right_reverse_pulse_ = currentRightReversePulse_;
    
    motor_state_ = MotorState::EMERGENCY_STOP;
    // Note: physical_emergency_stop_latched_ is NOT set here (communication loss)
    emergency_recovery_pending_ = true; // NEW: Require first START to clear emergency state
}

// Physical emergency stop: triggered by physical button press
void MotorController::physicalEmergencyStop() {
    // Start decay process
    is_decaying_ = true;
    decay_start_time_ = millis();
    
    // Store current pulse values as decay start point
    decay_start_left_pulse_ = currentLeftPulse_;
    decay_start_right_pulse_ = currentRightPulse_;
    decay_start_left_reverse_pulse_ = currentLeftReversePulse_;
    decay_start_right_reverse_pulse_ = currentRightReversePulse_;
    
    motor_state_ = MotorState::EMERGENCY_STOP;
    physical_emergency_stop_latched_ = true; // Set flag for physical button
    emergency_recovery_pending_ = true; // NEW: Require first START to clear emergency state
}

// Clear emergency stop state without recalibrating
void MotorController::clearEmergencyStop() {
    if (motor_state_ == MotorState::EMERGENCY_STOP) {
        physical_emergency_stop_latched_ = false;
        setMotorState(MotorState::STOPPED);
    }
}

// Update loop for smoothing and state checks
void MotorController::update() {
    // Guard: Do not update if motors are not attached
    if (!leftMotor_.attached()) {
        return;
    }

    if (!pulse_signals_started_) return;

    // Handle calibration process (non-blocking)
    if (is_calibrating_) {
        updateCalibrationProcess();
        return; // Skip normal operation during calibration
    }

    if (is_decaying_) {
        updateDecayProcess();
    } else {
        updateNormalOperation();
    }

    writeToESCs();
}

// Handle emergency stop decay processing
void MotorController::updateDecayProcess() {
    unsigned long elapsed = millis() - decay_start_time_;
    
    if (elapsed >= DECAY_DURATION_MS) {
        // Decay complete - stop all motors
        currentLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        currentRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        currentLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
        currentRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
        targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
        targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
        is_decaying_ = false;
    } else {
        // Linear decay: calculate remaining ratio (1.0 -> 0.0)
        float decay_ratio = 1.0 - (float)elapsed / DECAY_DURATION_MS;
        
        // Calculate decayed pulse values
        int16_t left_delta = decay_start_left_pulse_ - DEFAULT_ESC_PULSE_STOP_US;
        int16_t right_delta = decay_start_right_pulse_ - DEFAULT_ESC_PULSE_STOP_US;
        int16_t left_reverse_delta = decay_start_left_reverse_pulse_ - REVERSE_SIGNAL_OFF_US;
        int16_t right_reverse_delta = decay_start_right_reverse_pulse_ - REVERSE_SIGNAL_OFF_US;
        
        currentLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US + (uint16_t)(left_delta * decay_ratio);
        currentRightPulse_ = DEFAULT_ESC_PULSE_STOP_US + (uint16_t)(right_delta * decay_ratio);
        currentLeftReversePulse_ = REVERSE_SIGNAL_OFF_US + (uint16_t)(left_reverse_delta * decay_ratio);
        currentRightReversePulse_ = REVERSE_SIGNAL_OFF_US + (uint16_t)(right_reverse_delta * decay_ratio);
    }
}

// Handle normal operation: timeout check and smoothing
void MotorController::updateNormalOperation() {
    unsigned long current_time = millis();
    
    // Throttle smoothing updates to SMOOTHING_INTERVAL_MS (e.g., 100Hz)
    // This ensures consistent behavior regardless of loop execution speed
    if (current_time - lastSmoothingTime_ < SMOOTHING_INTERVAL_MS) {
        return;
    }
    lastSmoothingTime_ = current_time;

    // Timeout check for joystick commands
    // Note: We keep motor_state as RUNNING even on timeout
    // This maintains Motor LED in solid ON state during operation
    // Motors will stop via drive() setting neutral pulses when no input
    if (motor_state_ == MotorState::RUNNING && (current_time - lastCommandTime_ > COMMAND_TIMEOUT_MS)) {
        // Do NOT call setMotorState(MotorState::STOPPED)
        // This keeps Motor LED ON (solid) as required
        
        // Ensure motors are stopped
        targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
        targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
        
        // Reset timer to avoid spam
        lastCommandTime_ = current_time;
    }

    // Apply smoothing (exponential moving average)
    // Determine smoothing factors dynamically
    // Use slower decay when stopping from Forward state to prevent abrupt stops
    int smoothing_left = SMOOTHING_FACTOR_NORMAL;
    int smoothing_right = SMOOTHING_FACTOR_NORMAL;

    if (targetLeftPulse_ == DEFAULT_ESC_PULSE_STOP_US && currentLeftReversePulse_ == REVERSE_SIGNAL_OFF_US) {
        smoothing_left = SMOOTHING_FACTOR_SLOW_STOP;
    }

    if (targetRightPulse_ == DEFAULT_ESC_PULSE_STOP_US && currentRightReversePulse_ == REVERSE_SIGNAL_OFF_US) {
        smoothing_right = SMOOTHING_FACTOR_SLOW_STOP;
    }

    currentLeftPulse_ = (currentLeftPulse_ * (smoothing_left - 1) + targetLeftPulse_) / smoothing_left;
    currentRightPulse_ = (currentRightPulse_ * (smoothing_right - 1) + targetRightPulse_) / smoothing_right;

    currentLeftReversePulse_ = targetLeftReversePulse_;
    currentRightReversePulse_ = targetRightReversePulse_;
}

// Write current pulse values to ESCs
void MotorController::writeToESCs() {
    // Guard: Only write if motors are attached
    if (!leftMotor_.attached()) {
        return;
    }
    
    leftMotor_.writeMicroseconds(currentLeftPulse_);
    rightMotor_.writeMicroseconds(currentRightPulse_);
    leftMotorReverse_.writeMicroseconds(currentLeftReversePulse_);
    rightMotorReverse_.writeMicroseconds(currentRightReversePulse_);
}

// --- State Management ---

bool MotorController::isCalibrated() {
    return calibrated_;
}

bool MotorController::isCalibrating() const {
    return is_calibrating_;
}

bool MotorController::isEmergencyStopped() const {
    return physical_emergency_stop_latched_;
}

bool MotorController::isFirstStartPending() const {
    return first_start_pending_;
}

bool MotorController::isPhysicalEmergencyLatched() const {
    return physical_emergency_stop_latched_;
}

bool MotorController::isEmergencyRecoveryPending() const {
    return emergency_recovery_pending_;
}

MotorState MotorController::getMotorState() {
    return motor_state_;
}

void MotorController::resume() {
    // Priority 1: Emergency recovery (1st START after emergency stop)
    if (emergency_recovery_pending_) {
        emergency_recovery_pending_ = false;
        physical_emergency_stop_latched_ = false; // Clear physical latch too
        first_start_pending_ = true; // Require second START
        setMotorState(MotorState::STOPPED);
        return;
    }
    
    // Priority 2: First START after calibration or emergency recovery
    if (first_start_pending_) {
        first_start_pending_ = false;
    }
    
    // Reset command timeout timer when starting motors
    // This prevents immediate timeout after pressing START
    lastCommandTime_ = millis();
    
    setMotorState(MotorState::RUNNING);
}

void MotorController::setMotorState(MotorState new_state) {
    if (motor_state_ == new_state) return;

    motor_state_ = new_state;

    switch (motor_state_) {
        case MotorState::STOPPED:
        case MotorState::EMERGENCY_STOP:
            targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
            targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
            targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
            targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
            break;
        case MotorState::RUNNING:
        case MotorState::REDUCED_POWER:
            // Motor is active and ready to respond to commands
            break;
    }
}

// Handle calibration process in non-blocking manner
void MotorController::updateCalibrationProcess() {
    const int MOTOR_LED_PIN = 8;  // StatusIndicator::LED_WHITE_MOTOR_PIN_SI
    const int LED_BRIGHTNESS = 38; // StatusIndicator::WHITE_LED_BRIGHTNESS
    unsigned long elapsed = millis() - calibration_step_start_time_;
    
    // Fast LED blinking during calibration (75ms interval - faster blink)
    static unsigned long last_led_toggle = 0;
    if (millis() - last_led_toggle >= 75) {
        static bool led_state = false;
        led_state = !led_state;
        analogWrite(MOTOR_LED_PIN, led_state ? LED_BRIGHTNESS : 0);
        last_led_toggle = millis();
    }
    
    switch (calibration_step_) {
        case CalibrationStep::MAX_PULSE:
            if (elapsed >= CALIBRATION_MAX_PULSE_DURATION_MS) {
                // Move to MIN_PULSE step
                leftMotor_.writeMicroseconds(calibration_min_pulse_);
                rightMotor_.writeMicroseconds(calibration_min_pulse_);
                leftMotorReverse_.writeMicroseconds(calibration_min_pulse_);
                rightMotorReverse_.writeMicroseconds(calibration_min_pulse_);
                calibration_step_ = CalibrationStep::MIN_PULSE;
                calibration_step_start_time_ = millis();
            }
            break;
            
        case CalibrationStep::MIN_PULSE:
            if (elapsed >= CALIBRATION_MIN_PULSE_DURATION_MS) {
                // Move to NEUTRAL_PULSE step
                leftMotor_.writeMicroseconds(calibration_neutral_pulse_);
                rightMotor_.writeMicroseconds(calibration_neutral_pulse_);
                leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
                rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
                calibration_step_ = CalibrationStep::NEUTRAL_PULSE;
                calibration_step_start_time_ = millis();
            }
            break;
            
        case CalibrationStep::NEUTRAL_PULSE:
            if (elapsed >= CALIBRATION_NEUTRAL_PULSE_DURATION_MS) {
                // Calibration complete
                calibrated_ = true;
                is_calibrating_ = false;
                first_start_pending_ = true; // Require second START to begin operation
                calibration_step_ = CalibrationStep::COMPLETE;
                setMotorState(MotorState::STOPPED);
                lastCommandTime_ = millis();
                
                // Turn off LED
                analogWrite(MOTOR_LED_PIN, 0);
            }
            break;
            
        case CalibrationStep::IDLE:
        case CalibrationStep::COMPLETE:
        default:
            // Should not reach here during calibration
            break;
    }
}