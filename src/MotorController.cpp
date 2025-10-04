#include "MotorController.h"
#include <Arduino.h> // For Serial, delay, map, constrain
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
    Serial.println("[MOTOR] Servos attached and reset.");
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

    if (leftMotor_.attached()) {
        leftMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        rightMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    }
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
    // Guard: Only allow calibration once per power cycle
    if (calibrated_) {
        Serial.println("[MOTOR] WARNING: Calibration already completed. Ignoring request.");
        Serial.println("[MOTOR] Calibration can only be performed once per power cycle.");
        return;
    }
    
    startPulseSignals();
    is_calibrating_ = true;
    Serial.println("[MOTOR] Starting ESC calibration sequence...");

    // LED pins for direct control during blocking calibration
    const int MOTOR_LED_PIN = 8;  // StatusIndicator::LED_WHITE_MOTOR_PIN_SI
    const int LED_BRIGHTNESS = 38; // StatusIndicator::WHITE_LED_BRIGHTNESS
    
    // Helper lambda to blink LED during delay
    auto blinkingDelay = [](unsigned long ms, int led_pin, int brightness) {
        unsigned long start = millis();
        bool led_state = false;
        const unsigned long blink_interval = 150; // Very fast blink ON time
        const unsigned long off_interval = 150;   // Very fast blink OFF time
        unsigned long last_toggle = start;
        
        while (millis() - start < ms) {
            unsigned long current = millis();
            unsigned long threshold = led_state ? blink_interval : off_interval;
            if (current - last_toggle >= threshold) {
                led_state = !led_state;
                analogWrite(led_pin, led_state ? brightness : 0);
                last_toggle = current;
            }
        }
    };

    leftMotor_.writeMicroseconds(max_pulse);
    rightMotor_.writeMicroseconds(max_pulse);
    leftMotorReverse_.writeMicroseconds(max_pulse);
    rightMotorReverse_.writeMicroseconds(max_pulse);
    blinkingDelay(2000, MOTOR_LED_PIN, LED_BRIGHTNESS);

    leftMotor_.writeMicroseconds(min_pulse);
    rightMotor_.writeMicroseconds(min_pulse);
    leftMotorReverse_.writeMicroseconds(min_pulse);
    rightMotorReverse_.writeMicroseconds(min_pulse);
    blinkingDelay(3000, MOTOR_LED_PIN, LED_BRIGHTNESS);

    leftMotor_.writeMicroseconds(neutral_pulse);
    rightMotor_.writeMicroseconds(neutral_pulse);
    leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    blinkingDelay(1000, MOTOR_LED_PIN, LED_BRIGHTNESS);

    Serial.println("[MOTOR] ESC calibration sequence complete.");
    calibrated_ = true;
    is_calibrating_ = false;
    first_start_pending_ = true; // Set flag: waiting for first START button (2nd START needed)
    setMotorState(MotorState::STOPPED); // Keep STOPPED state after calibration
    lastCommandTime_ = millis(); // Update to prevent immediate timeout
    
    Serial.println("[MOTOR] ===== Calibration Status =====");
    Serial.printf("[MOTOR] calibrated_ = %s\n", calibrated_ ? "true" : "false");
    Serial.printf("[MOTOR] is_calibrating_ = %s\n", is_calibrating_ ? "true" : "false");
    Serial.printf("[MOTOR] first_start_pending_ = %s\n", first_start_pending_ ? "true" : "false");
    Serial.printf("[MOTOR] motor_state_ = %d (STOPPED=0, RUNNING=1, REDUCED_POWER=2, EMERGENCY_STOP=3)\n", static_cast<int>(motor_state_));
    Serial.println("[MOTOR] Motor LED will BLINK until 2nd START button is pressed");
    Serial.println("[MOTOR] ==================================");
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
            forward_power = 0;
            turn_power = -adjusted_distance;
        } else if (strcmp(zone, "right") == 0) {
            forward_power = 0;
            turn_power = adjusted_distance;
        }
    } else {
        // No zone - stop motors
        targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
        targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
        targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
        return;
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
    Serial.println("[MOTOR] STOP button pressed.");
    Serial.printf("[MOTOR] Before stop - motor_state: %d, first_start_pending: %s\n",
                  static_cast<int>(motor_state_), first_start_pending_ ? "true" : "false");
    
    // Clear first_start_pending when user presses STOP
    // This ensures Motor LED will blink after calibration->STOP
    if (first_start_pending_) {
        Serial.println("[MOTOR] Clearing first_start_pending flag on STOP button press");
        first_start_pending_ = false;
    }
    
    setMotorState(MotorState::STOPPED);
    
    Serial.println("[MOTOR] Motors stopped (safe stop).");
    Serial.printf("[MOTOR] After stop - motor_state: %d, first_start_pending: %s\n",
                  static_cast<int>(motor_state_), first_start_pending_ ? "true" : "false");
    Serial.println("[MOTOR] Motor LED should be BLINKING - motor is STOPPED");
}

// Emergency stop: decay stop over 1 second (for communication loss)
void MotorController::emergencyStop() {
    Serial.println("[MOTOR] Emergency stop triggered (communication loss)! Starting decay...");
    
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
    
    Serial.printf("[MOTOR] Motor state set to EMERGENCY_STOP (%d)\n", static_cast<int>(motor_state_));
    Serial.printf("[MOTOR] Physical emergency latched: %s (should be false for comm loss)\n", 
                  physical_emergency_stop_latched_ ? "true" : "false");
    Serial.printf("[MOTOR] Emergency recovery pending: %s (requires first START to clear)\n",
                  emergency_recovery_pending_ ? "true" : "false");
}

// Physical emergency stop: triggered by physical button press
void MotorController::physicalEmergencyStop() {
    Serial.println("[MOTOR] Physical emergency stop button pressed! Starting decay...");
    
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
    
    Serial.printf("[MOTOR] Motor state set to EMERGENCY_STOP (%d)\n", static_cast<int>(motor_state_));
    Serial.println("[MOTOR] Physical emergency latched: true");
    Serial.printf("[MOTOR] Emergency recovery pending: %s (requires first START to clear)\n",
                  emergency_recovery_pending_ ? "true" : "false");
}

// Clear emergency stop state without recalibrating
void MotorController::clearEmergencyStop() {
    if (motor_state_ == MotorState::EMERGENCY_STOP) {
        physical_emergency_stop_latched_ = false;
        setMotorState(MotorState::STOPPED);
        Serial.println("[MOTOR] Emergency stop cleared. Motors are stopped.");
    }
}

// Update loop for smoothing and state checks
void MotorController::update() {
    if (!pulse_signals_started_) return;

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
        Serial.println("[MOTOR] Decay complete. Motors stopped.");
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
    
    // Timeout check for joystick commands
    // Note: We keep motor_state as RUNNING even on timeout
    // This maintains Motor LED in solid ON state during operation
    // Motors will stop via drive() setting neutral pulses when no input
    if (motor_state_ == MotorState::RUNNING && (current_time - lastCommandTime_ > COMMAND_TIMEOUT_MS)) {
        Serial.println("[MOTOR] Joystick command timeout detected.");
        Serial.println("[MOTOR] Motors stopped, but keeping RUNNING state for LED.");
        Serial.println("[MOTOR] Press STOP button to return to STOPPED state.");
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
    currentLeftPulse_ = (currentLeftPulse_ * 7 + targetLeftPulse_) / 8;
    currentRightPulse_ = (currentRightPulse_ * 7 + targetRightPulse_) / 8;
    currentLeftReversePulse_ = targetLeftReversePulse_;
    currentRightReversePulse_ = targetRightReversePulse_;
}

// Write current pulse values to ESCs
void MotorController::writeToESCs() {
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
    Serial.println("[MOTOR] ===== RESUME (START button) =====");
    Serial.printf("[MOTOR] Current state: motor_state=%d, emergency_recovery_pending=%s, first_start_pending=%s\n",
                  static_cast<int>(motor_state_),
                  emergency_recovery_pending_ ? "true" : "false",
                  first_start_pending_ ? "true" : "false");
    
    // Priority 1: Emergency recovery (1st START after emergency stop)
    if (emergency_recovery_pending_) {
        Serial.println("[MOTOR] >>> FIRST START after emergency stop <<<");
        Serial.println("[MOTOR] Clearing emergency recovery flag.");
        Serial.println("[MOTOR] Setting first_start_pending=true (requires 2nd START for operation)");
        
        emergency_recovery_pending_ = false;
        physical_emergency_stop_latched_ = false; // Clear physical latch too
        first_start_pending_ = true; // Require second START
        setMotorState(MotorState::STOPPED);
        
        Serial.println("[MOTOR] Emergency state cleared. RED LED OFF.");
        Serial.println("[MOTOR] Motor state: STOPPED (awaiting 2nd START)");
        Serial.println("[MOTOR] Motor LED should now be ON (solid) - waiting for 2nd START");
        Serial.println("[MOTOR] =====================================");
        return;
    }
    
    // Priority 2: First START after calibration or emergency recovery
    if (first_start_pending_) {
        Serial.println("[MOTOR] >>> SECOND START (post-calibration or post-emergency) <<<");
        Serial.println("[MOTOR] Clearing first_start_pending flag.");
        first_start_pending_ = false;
    }
    
    // Reset command timeout timer when starting motors
    // This prevents immediate timeout after pressing START
    lastCommandTime_ = millis();
    Serial.printf("[MOTOR] Command timer reset to %lu ms\n", lastCommandTime_);
    
    setMotorState(MotorState::RUNNING);
    Serial.println("[MOTOR] START button pressed. Motors resumed.");
    Serial.printf("[MOTOR] Motor state: RUNNING, first_start_pending: %s\n", 
                  first_start_pending_ ? "true" : "false");
    Serial.println("[MOTOR] Motor LED should now be ON (solid).");
    Serial.println("[MOTOR] Motors are OPERATIONAL - joystick control enabled");
    Serial.println("[MOTOR] =====================================");
}

void MotorController::setMotorState(MotorState new_state) {
    if (motor_state_ == new_state) return;

    const char* state_names[] = {"STOPPED", "RUNNING", "REDUCED_POWER", "EMERGENCY_STOP"};
    Serial.printf("[MOTOR] State changing: %s (%d) -> %s (%d)\n", 
                  state_names[static_cast<int>(motor_state_)], static_cast<int>(motor_state_),
                  state_names[static_cast<int>(new_state)], static_cast<int>(new_state));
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