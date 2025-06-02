#ifndef MOTOR_CONTROLLER_H
#define MOTOR_CONTROLLER_H

#include <Arduino.h>
#include <Servo.h>
#include "Logger.h" // Include Logger header

// Default ESC Pulse definitions
const uint16_t DEFAULT_ESC_PULSE_STOP_US = 1500;
const uint16_t DEFAULT_ESC_PULSE_FORWARD_HIGH_US = 1940;
const uint16_t DEFAULT_ESC_PULSE_REVERSE_HIGH_US = 1100;
const float DEFAULT_MAX_JOYSTICK_DISPLACEMENT = 82.5; // (135 - 52.5)
const uint16_t PULSE_SMOOTHING_STEP = 5; // Max change in pulse width per update cycle
static const unsigned long COMMAND_TIMEOUT_MS = 500; // Timeout for command reception

class MotorController {
public:
    MotorController(int left_motor_pin, int right_motor_pin, Logger& logger); // Added logger reference
    void attach();
    void calibrateESCs(uint16_t max_pulse = DEFAULT_ESC_PULSE_FORWARD_HIGH_US,
                       uint16_t min_pulse = DEFAULT_ESC_PULSE_REVERSE_HIGH_US,
                       uint16_t neutral_pulse = DEFAULT_ESC_PULSE_STOP_US);
    void drive(float x_val, float y_val, float max_joystick_displacement = DEFAULT_MAX_JOYSTICK_DISPLACEMENT);
    void stopMotors();
    void setRawPulse(int left_pulse, int right_pulse); // For direct pulse control if needed
    bool isCalibrated(); // New method to check calibration status
    void update(); // New method for smoothing

private:
    Servo leftMotor_;
    Servo rightMotor_;
    int left_motor_pin_;
    int right_motor_pin_;
    bool calibrated_ = false; // New flag for calibration status
    Logger& logger_; // Added logger reference

    unsigned long lastCommandTime_; // Last time a command was received
    uint16_t currentLeftPulse_;
    uint16_t currentRightPulse_;
    uint16_t targetLeftPulse_;
    uint16_t targetRightPulse_;

    uint16_t esc_pulse_stop_us_;
    uint16_t esc_pulse_forward_high_us_;
    uint16_t esc_pulse_reverse_high_us_;

    int mapPowerToPulse(float power, bool is_left_motor);
};

#endif // MOTOR_CONTROLLER_H
