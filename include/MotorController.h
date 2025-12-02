#ifndef MOTOR_CONTROLLER_H
#define MOTOR_CONTROLLER_H

#include <Arduino.h>
#include <Servo.h>
#include "SystemState.h"  // Use unified state definitions

class MotorController {
public:
    // ESC Pulse width definitions (in microseconds)
    static constexpr uint16_t DEFAULT_ESC_PULSE_STOP_US = 1100;
    static constexpr uint16_t DEFAULT_ESC_PULSE_NEUTRAL_US = 1500;
    static constexpr uint16_t DEFAULT_ESC_PULSE_FORWARD_HIGH_US = 1940;
    static constexpr uint16_t DEFAULT_ESC_PULSE_REVERSE_HIGH_US = 1100;
    
    // Reverse signal control: 1100μs=OFF, 1940μs=ON
    static constexpr uint16_t REVERSE_SIGNAL_OFF_US = 1100;
    static constexpr uint16_t REVERSE_SIGNAL_ON_US = 1940;
    
    // Joystick and timing constants
    static constexpr float DEFAULT_MAX_JOYSTICK_DISPLACEMENT = 82.5f;
    static constexpr unsigned long COMMAND_TIMEOUT_MS = 2000;
    
    MotorController(int left_motor_pin, int left_motor_reverse_pin, int right_motor_pin, int right_motor_reverse_pin);
    void attach();
    void startPulseSignals();
    void calibrateESCs(uint16_t max_pulse = DEFAULT_ESC_PULSE_FORWARD_HIGH_US,
                       uint16_t min_pulse = DEFAULT_ESC_PULSE_REVERSE_HIGH_US,
                       uint16_t neutral_pulse = DEFAULT_ESC_PULSE_STOP_US);
    void drive(float joystick_x, float joystick_y, float joystick_radius = DEFAULT_MAX_JOYSTICK_DISPLACEMENT, const char* zone = "");
    void stopMotors();
    void emergencyStop();
    void physicalEmergencyStop(); // Emergency stop triggered by physical button
    void reset();
    void update();
    void resume();
    void clearEmergencyStop();

    // State management
    bool isCalibrated();
    bool isCalibrating() const; // New method to check if calibration is in progress
    MotorState getMotorState();
    void setMotorState(MotorState new_state);
    bool isEmergencyStopped() const;
    bool isFirstStartPending() const; // Check if waiting for first START after calibration
    bool isPhysicalEmergencyLatched() const; // Check if physical emergency button was pressed
    bool isEmergencyRecoveryPending() const; // Check if waiting for first START after emergency stop

private:
    Servo leftMotor_;
    Servo leftMotorReverse_;
    Servo rightMotor_;
    Servo rightMotorReverse_;
    int left_motor_pin_;
    int left_motor_reverse_pin_;
    int right_motor_pin_;
    int right_motor_reverse_pin_;

    // State variables
    MotorState motor_state_;
    bool is_calibrating_;
    bool calibrated_;
    bool first_start_pending_; // True after calibration, false after first START
    bool physical_emergency_stop_latched_;
    bool emergency_recovery_pending_; // True after emergency stop, cleared by first START
    bool pulse_signals_started_;
    unsigned long lastCommandTime_;
    
    // Motor pulse control
    uint16_t currentLeftPulse_;
    uint16_t currentRightPulse_;
    uint16_t targetLeftPulse_;
    uint16_t targetRightPulse_;
    uint16_t currentLeftReversePulse_;
    uint16_t currentRightReversePulse_;
    uint16_t targetLeftReversePulse_;
    uint16_t targetRightReversePulse_;
    
    // Emergency stop decay control
    bool is_decaying_;
    unsigned long decay_start_time_;
    uint16_t decay_start_left_pulse_;
    uint16_t decay_start_right_pulse_;
    uint16_t decay_start_left_reverse_pulse_;
    uint16_t decay_start_right_reverse_pulse_;
    static constexpr unsigned long DECAY_DURATION_MS = 1000;
    static constexpr unsigned long DECAY_UPDATE_INTERVAL_MS = 20;
    
    // Smoothing control
    unsigned long lastSmoothingTime_;
    static constexpr unsigned long SMOOTHING_INTERVAL_MS = 10; // 100Hz update rate
    static constexpr int SMOOTHING_FACTOR_NORMAL = 8;
    static constexpr int SMOOTHING_FACTOR_SLOW_STOP = 64; // Slower decay for stopping

    // Calibration state management (non-blocking)
    enum class CalibrationStep {
        IDLE,
        MAX_PULSE,
        MIN_PULSE,
        NEUTRAL_PULSE,
        COMPLETE
    };
    CalibrationStep calibration_step_;
    unsigned long calibration_step_start_time_;
    uint16_t calibration_max_pulse_;
    uint16_t calibration_min_pulse_;
    uint16_t calibration_neutral_pulse_;
    static constexpr unsigned long CALIBRATION_MAX_PULSE_DURATION_MS = 2000;
    static constexpr unsigned long CALIBRATION_MIN_PULSE_DURATION_MS = 3000;
    static constexpr unsigned long CALIBRATION_NEUTRAL_PULSE_DURATION_MS = 1000;
    
    // Internal helper functions
    void updateDecayProcess();
    void updateNormalOperation();
    void updateCalibrationProcess();
    void writeToESCs();
    
    // ESC calibration values
    uint16_t esc_pulse_stop_us_;
    uint16_t esc_pulse_forward_high_us_;
    uint16_t esc_pulse_reverse_high_us_;
};

#endif // MOTOR_CONTROLLER_H
