#ifndef WEBSOCKET_MANAGER_H
#define WEBSOCKET_MANAGER_H

#include <WebsocketsServer.h>
#include "MotorController.h"

// Forward declaration for ArduinoJson
namespace ArduinoJson {
    class JsonDocument;
}

class WebSocketManager {
public:
    WebSocketManager(MotorController& motorController);
    void begin();
    void loop();

private:
    // Constants
    static const uint16_t WEBSOCKET_PORT = 81;
    static const uint8_t NO_CONTROLLER = 255;
    static const unsigned long PING_INTERVAL_MS = 10000;
    static const unsigned long PONG_TIMEOUT_MS = 5000;

    // JSON Keys
    static const char* KEY_ACTION;
    static const char* KEY_STATUS;
    static const char* KEY_ERROR;
    static const char* KEY_X;
    static const char* KEY_Y;
    static const char* KEY_MAX_D;
    static const char* KEY_CALIBRATED;

    // JSON Action Values
    static const char* ACTION_PING;
    static const char* ACTION_PONG;
    static const char* ACTION_JOYSTICK;
    static const char* ACTION_START;
    static const char* ACTION_STOP;

    // Member variables
    WebsocketsServer websocketsServer_;
    MotorController& motorController_;
    uint8_t controller_num_;
    bool controller_active_;
    unsigned long last_ping_time_;
    unsigned long last_pong_times_[WEBSOCKETS_SERVER_CLIENT_MAX];

    // Event handlers
    void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length);
    void handleClientConnected(uint8_t num);
    void handleClientDisconnected(uint8_t num);
    void handleTextMessage(uint8_t num, const uint8_t* payload, size_t length);

    // Command processing helpers
    void handleControlAction(uint8_t num, const ArduinoJson::JsonDocument& doc);
    bool checkControlPermission(uint8_t num);

    // Response helpers
    void sendJsonResponse(uint8_t num, const ArduinoJson::JsonDocument& doc);
    void sendErrorResponse(uint8_t num, const char* message);
    void sendStatusResponse(uint8_t num, const char* message);

    // Heartbeat
    void checkHeartbeat();
};

#endif // WEBSOCKET_MANAGER_H
