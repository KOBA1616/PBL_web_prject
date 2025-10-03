#ifndef STATUS_INDICATOR_H
#define STATUS_INDICATOR_H

#include <Arduino.h>
#include "MotorController.h"
#include "WebSocketManager.h"

class StatusIndicator {
public:
    // LED pins - centralized management
    static constexpr int LED_WHITE_COMM_PIN_SI = 5;
    static constexpr int LED_WHITE_MOTOR_PIN_SI = 8;
    static constexpr int LED_RED_EMERGENCY_PIN_SI = 9;
    
    // LED brightness control (PWM 0-255)
    static constexpr int WHITE_LED_BRIGHTNESS = 38;  // ~15% brightness (255 * 0.15)
    static constexpr int RED_LED_BRIGHTNESS = 255;   // 100% brightness
    
    // Blink timing constants - separate ON/OFF times for better visibility
    static constexpr unsigned long BLINK_ON_MS = 500;           // Normal blink ON time
    static constexpr unsigned long BLINK_OFF_MS = 500;          // Normal blink OFF time
    static constexpr unsigned long FAST_BLINK_ON_MS = 300;      // Fast blink ON time (longer)
    static constexpr unsigned long FAST_BLINK_OFF_MS = 200;     // Fast blink OFF time (shorter)
    
    StatusIndicator();
    void begin();
    void update(ConnectionStatus conn_status, MotorState motor_state, bool is_calibrating, bool is_calibrated, bool first_start_pending, bool http_accessed);

private:
    unsigned long last_blink_time_;
    bool blink_state_;
    unsigned long last_fast_blink_time_;
    bool fast_blink_state_;

    void set_led(int pin, bool on);
    void updateBlinkStates();
    void calculateLEDStates(ConnectionStatus conn_status, MotorState motor_state, 
                           bool is_calibrating, bool is_calibrated, bool first_start_pending, bool http_accessed,
                           bool& emergency_led, bool& motor_led, bool& comm_led);
};

#endif // STATUS_INDICATOR_H