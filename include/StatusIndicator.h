#ifndef STATUS_INDICATOR_H
#define STATUS_INDICATOR_H

#include <Arduino.h>
#include "MotorController.h"
#include "WebSocketManager.h"

// Define the LED pins within this class to centralize management
const int LED_WHITE_COMM_PIN_SI = 5;    // SI for StatusIndicator to avoid redefinition issues
const int LED_WHITE_MOTOR_PIN_SI = 8;
const int LED_RED_EMERGENCY_PIN_SI = 9;

class StatusIndicator {
public:
    StatusIndicator();
    void begin();
    void update(ConnectionStatus conn_status, MotorState motor_state, bool is_calibrating, bool is_calibrated, bool http_accessed);

private:
    unsigned long last_blink_time_ = 0;
    bool blink_state_ = false;
    unsigned long last_fast_blink_time_ = 0;
    bool fast_blink_state_ = false;

    void set_led(int pin, bool on);
};

#endif // STATUS_INDICATOR_H