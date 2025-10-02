#ifndef MOTOR_CONTROLLER_H
#define MOTOR_CONTROLLER_H

#include <Arduino.h>
#include <Servo.h>

enum class MotorState {
    STOPPED,
    RUNNING,
    REDUCED_POWER, // For reconnecting
    EMERGENCY_STOP
};

// Default ESC Pulse definitions
const uint16_t DEFAULT_ESC_PULSE_STOP_US = 1100;  // 停止時は1100μs
const uint16_t DEFAULT_ESC_PULSE_NEUTRAL_US = 1500; // ニュートラル位置は1500μs
const uint16_t DEFAULT_ESC_PULSE_STANDBY_US = 1100; // 待機状態は1100μs（スタートボタン押下前）
const uint16_t DEFAULT_ESC_PULSE_FORWARD_HIGH_US = 1940;
const uint16_t DEFAULT_ESC_PULSE_REVERSE_HIGH_US = 1100;
// Reverse signal definitions: 1100μs=OFF, 1940μs=ON
const uint16_t REVERSE_SIGNAL_OFF_US = 1100;
const uint16_t REVERSE_SIGNAL_ON_US = 1940;
const float DEFAULT_MAX_JOYSTICK_DISPLACEMENT = 82.5; // (135 - 52.5)
const uint16_t PULSE_SMOOTHING_STEP = 3; // Max change in pulse width per update cycle (reduced for smoother motion)
static const unsigned long COMMAND_TIMEOUT_MS = 2000; // Timeout for command reception (reduced for faster reconnect logic)
static const unsigned long ZERO_SIGNAL_IGNORE_MS = 50; // Ignore zero signals for this duration during operation (reduced for faster response)

class MotorController {
public:
    MotorController(int left_motor_pin, int left_motor_reverse_pin, int right_motor_pin, int right_motor_reverse_pin, int emergency_stop_pin); // Add emergency stop pin
    void attach();
    void startPulseSignals(); // ★ 追加: パルス信号開始メソッド
    void calibrateESCs(uint16_t max_pulse = DEFAULT_ESC_PULSE_FORWARD_HIGH_US,
                       uint16_t min_pulse = DEFAULT_ESC_PULSE_REVERSE_HIGH_US,
                       uint16_t neutral_pulse = DEFAULT_ESC_PULSE_STOP_US);
    void drive(float joystick_x, float joystick_y, float joystick_radius = DEFAULT_MAX_JOYSTICK_DISPLACEMENT);
    void stopMotors();
    void emergencyStop(); // New method for explicit emergency stop
    void checkEmergencyButton(); // ★ 追加: New method to check the physical button
    void reset();         // New method to reset all states
    void update(); // New method for smoothing

    // State management
    bool isCalibrated();
    MotorState getMotorState();
    void setMotorState(MotorState new_state);

private:
    Servo leftMotor_;
    Servo leftMotorReverse_;
    Servo rightMotor_;
    Servo rightMotorReverse_;
    int left_motor_pin_;
    int left_motor_reverse_pin_;
    int right_motor_pin_;
    int right_motor_reverse_pin_;
    int emergency_stop_pin_; // ★ 追加: Emergency stop pin

    // State variables
    MotorState motor_state_;
    bool calibrated_ = false; // New flag for calibration status
    bool pulse_signals_started_ = false; // ★ 追加: パルス信号開始フラグ
    unsigned long lastCommandTime_; // Last time a command was received
    unsigned long lastNonZeroCommandTime_; // Last time a non-zero command was received
    bool isMotorActive_; // Flag to track if motors are actively running
    uint16_t currentLeftPulse_;
    uint16_t currentRightPulse_;
    uint16_t targetLeftPulse_;
    uint16_t targetRightPulse_;
    uint16_t currentLeftReversePulse_;
    uint16_t currentRightReversePulse_;
    uint16_t targetLeftReversePulse_;
    uint16_t targetRightReversePulse_;    uint16_t esc_pulse_stop_us_;
    uint16_t esc_pulse_forward_high_us_;
    uint16_t esc_pulse_reverse_high_us_;

    // int mapPowerToPulse(float power, bool is_left_motor); // ★削除: 未使用のため削除
};

#endif // MOTOR_CONTROLLER_H
