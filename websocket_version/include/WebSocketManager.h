#ifndef WEBSOCKET_MANAGER_H
#define WEBSOCKET_MANAGER_H

#include <WebsocketsServer.h>
#include "MotorController.h"

class WebSocketManager {
public:
    WebSocketManager(MotorController& motorController);
    void begin();
    void loop();

private:
    WebsocketsServer websocketsServer_;
    MotorController& motorController_;

    void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length);
};

#endif // WEBSOCKET_MANAGER_H
