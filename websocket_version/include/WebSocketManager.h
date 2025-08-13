#ifndef WEBSOCKET_MANAGER_H
#define WEBSOCKET_MANAGER_H

#include <WebsocketsServer.h>
#include "MotorController.h"

// Define constants for heartbeat mechanism
const unsigned long PING_INTERVAL_MS = 10000; // 10 seconds
const unsigned long PONG_TIMEOUT_MS = 5000;  // 5 seconds

class WebSocketManager {
public:
    WebSocketManager(MotorController& motorController);
    void begin();
    void loop();

private:
    WebsocketsServer websocketsServer_;
    MotorController& motorController_;

    // Controller state
    uint8_t controller_num_;
    bool controller_active_;

    // Heartbeat state
    unsigned long last_ping_time_;
    unsigned long last_pong_times_[WEBSOCKETS_SERVER_CLIENT_MAX];

    void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length);
    void checkHeartbeat();
};

#endif // WEBSOCKET_MANAGER_H
