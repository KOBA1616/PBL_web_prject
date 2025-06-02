#include "MotorController.h"
#include <Arduino.h> // For Serial, delay, map, constrain
// Logger will be passed if needed, or use a global one

// ESC Pulse definitions from header are used as defaults or can be overridden.
// We will use the member variables initialized by constructor or defaults.

MotorController::MotorController(int left_motor_pin, int right_motor_pin, Logger& logger)
    : left_motor_pin_(left_motor_pin), right_motor_pin_(right_motor_pin),
      logger_(logger),
      calibrated_(false),
      esc_pulse_stop_us_(DEFAULT_ESC_PULSE_STOP_US),
      esc_pulse_forward_high_us_(DEFAULT_ESC_PULSE_FORWARD_HIGH_US),
      esc_pulse_reverse_high_us_(DEFAULT_ESC_PULSE_REVERSE_HIGH_US),
      currentLeftPulse_(DEFAULT_ESC_PULSE_STOP_US),
      currentRightPulse_(DEFAULT_ESC_PULSE_STOP_US),
      targetLeftPulse_(DEFAULT_ESC_PULSE_STOP_US),
      targetRightPulse_(DEFAULT_ESC_PULSE_STOP_US),
      lastCommandTime_(0) { // Initialize lastCommandTime_
    // Initialization, if any, beyond attaching pins
}

void MotorController::attach() {
    leftMotor_.attach(left_motor_pin_);
    rightMotor_.attach(right_motor_pin_);
    // Ensure motors are stopped (at neutral) upon attaching
    leftMotor_.writeMicroseconds(esc_pulse_stop_us_);
    rightMotor_.writeMicroseconds(esc_pulse_stop_us_);
    currentLeftPulse_ = esc_pulse_stop_us_;
    currentRightPulse_ = esc_pulse_stop_us_;
    targetLeftPulse_ = esc_pulse_stop_us_;
    targetRightPulse_ = esc_pulse_stop_us_;
    lastCommandTime_ = millis(); // Initialize on attach
    logger_.info("MotorController: ESCs attached and set to neutral.");
}

// Implementation matches header declaration (with default arguments)
void MotorController::calibrateESCs(uint16_t max_pulse, uint16_t min_pulse, uint16_t neutral_pulse) {
    logger_.info("MotorController: Starting ESC calibration sequence...");

    // Step 1: Sending MAX pulse
    logger_.debugf("Step 1: Sending MAX pulse (%dus).", max_pulse);
    leftMotor_.writeMicroseconds(max_pulse);
    rightMotor_.writeMicroseconds(max_pulse);
    delay(2000); // Delay from reference after MAX

    // Step 2: Sending MIN pulse
    logger_.debugf("Step 2: Sending MIN pulse (%dus).", min_pulse);
    leftMotor_.writeMicroseconds(min_pulse);
    rightMotor_.writeMicroseconds(min_pulse);
    delay(3000); // Delay from reference after MIN

    // Step 3: Sending NEUTRAL pulse
    logger_.debugf("Step 3: Sending NEUTRAL pulse (%dus).", neutral_pulse);
    leftMotor_.writeMicroseconds(neutral_pulse);
    rightMotor_.writeMicroseconds(neutral_pulse);

    // After calibration, motors should be at neutral and targets reflect this
    currentLeftPulse_ = neutral_pulse;
    currentRightPulse_ = neutral_pulse;
    targetLeftPulse_ = neutral_pulse;
    targetRightPulse_ = neutral_pulse;

    logger_.info("MotorController: ESC calibration sequence complete.");
    calibrated_ = true; // Set calibration flag
    delay(1000); // Give ESCs time to settle
}

// Implementation matches header declaration (with default arguments)
void MotorController::drive(float x_val, float y_val, float max_joystick_displacement) {
    // Normalize joystick input to -1.0 to 1.0 range
    // Assuming y_val from JS: positive Y is "down", negative Y is "up".
    // If "handle up" = forward, then norm_y should use -y_val.
    float norm_y = -y_val / max_joystick_displacement; // Invert Y based on typical joystick behavior
    float norm_x = x_val / max_joystick_displacement;

    norm_y = constrain(norm_y, -1.0, 1.0);
    norm_x = constrain(norm_x, -1.0, 1.0);

    float forward_power = norm_y;
    float turn_power = norm_x;

    float left_power = forward_power - turn_power;
    float right_power = forward_power + turn_power;

    left_power = constrain(left_power, -1.0, 1.0);
    right_power = constrain(right_power, -1.0, 1.0);

    int calculated_left_target_pulse;
    int calculated_right_target_pulse;

    if (left_power >= 0) {
        calculated_left_target_pulse = map(left_power * 100, 0, 100, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
    } else {
        calculated_left_target_pulse = map(left_power * 100, -100, 0, esc_pulse_reverse_high_us_, esc_pulse_stop_us_);
    }

    if (right_power >= 0) {
        calculated_right_target_pulse = map(right_power * 100, 0, 100, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
    } else {
        calculated_right_target_pulse = map(right_power * 100, -100, 0, esc_pulse_reverse_high_us_, esc_pulse_stop_us_);
    }

    targetLeftPulse_ = constrain(calculated_left_target_pulse, esc_pulse_reverse_high_us_, esc_pulse_forward_high_us_);
    targetRightPulse_ = constrain(calculated_right_target_pulse, esc_pulse_reverse_high_us_, esc_pulse_forward_high_us_);
    lastCommandTime_ = millis(); // Update last command time
    
    // Do not write to motors directly here, update() will handle it
    // logger_.debugf("MotorController: New targets L:%d R:%d", targetLeftPulse_, targetRightPulse_);
}

void MotorController::stopMotors() {
    logger_.info("MotorController: Stopping motors (setting targets and current to neutral).");
    targetLeftPulse_ = esc_pulse_stop_us_;
    targetRightPulse_ = esc_pulse_stop_us_;
    // For immediate stop, also force current pulse and write
    currentLeftPulse_ = esc_pulse_stop_us_;
    currentRightPulse_ = esc_pulse_stop_us_;
    leftMotor_.writeMicroseconds(esc_pulse_stop_us_);
    rightMotor_.writeMicroseconds(esc_pulse_stop_us_);
    lastCommandTime_ = millis(); // Update last command time as this is a command
}

void MotorController::setRawPulse(int left_pulse, int right_pulse) {
    // This method bypasses smoothing and sets targets directly, then updates current pulses.
    targetLeftPulse_ = constrain(left_pulse, esc_pulse_reverse_high_us_, esc_pulse_forward_high_us_);
    targetRightPulse_ = constrain(right_pulse, esc_pulse_reverse_high_us_, esc_pulse_forward_high_us_);
    currentLeftPulse_ = targetLeftPulse_;
    currentRightPulse_ = targetRightPulse_;
    leftMotor_.writeMicroseconds(currentLeftPulse_);
    rightMotor_.writeMicroseconds(currentRightPulse_);
    lastCommandTime_ = millis(); // Update last command time
    // logger_.debugf("MotorController: Raw pulse set L:%d R:%d", currentLeftPulse_, currentRightPulse_);
}

void MotorController::update() {
    // Check for command timeout
    if (millis() - lastCommandTime_ > COMMAND_TIMEOUT_MS) {
        if (targetLeftPulse_ != esc_pulse_stop_us_ || targetRightPulse_ != esc_pulse_stop_us_) {
            logger_.warn("MotorController: Command timeout! Stopping motors.");
            targetLeftPulse_ = esc_pulse_stop_us_;
            targetRightPulse_ = esc_pulse_stop_us_;
            // Smoothing will take care of gradual stop
        }
    }

    bool changed = false;

    // Smooth left motor pulse
    if (currentLeftPulse_ != targetLeftPulse_) {
        changed = true;
        if (targetLeftPulse_ > currentLeftPulse_) {
            currentLeftPulse_ = min(targetLeftPulse_, (uint16_t)(currentLeftPulse_ + PULSE_SMOOTHING_STEP));
        } else {
            currentLeftPulse_ = max(targetLeftPulse_, (uint16_t)(currentLeftPulse_ - PULSE_SMOOTHING_STEP));
        }
    }

    // Smooth right motor pulse
    if (currentRightPulse_ != targetRightPulse_) {
        changed = true;
        if (targetRightPulse_ > currentRightPulse_) {
            currentRightPulse_ = min(targetRightPulse_, (uint16_t)(currentRightPulse_ + PULSE_SMOOTHING_STEP));
        } else {
            currentRightPulse_ = max(targetRightPulse_, (uint16_t)(currentRightPulse_ - PULSE_SMOOTHING_STEP));
        }
    }

    if (changed) {
        leftMotor_.writeMicroseconds(currentLeftPulse_);
        rightMotor_.writeMicroseconds(currentRightPulse_);
        // logger_.debugf("MotorController Update: L:%d R:%d (Targets L:%d R:%d)", currentLeftPulse_, currentRightPulse_, targetLeftPulse_, targetRightPulse_);
    }
}

// New method implementation
bool MotorController::isCalibrated() {
    return calibrated_;
}

// mapPowerToPulse method is declared in .h but not defined in the provided .cpp.
// If it's intended to be used, its definition should be added.
// For now, the logic is directly in drive().
// int MotorController::mapPowerToPulse(float power, bool is_left_motor) {
//     // Implementation here
// }
