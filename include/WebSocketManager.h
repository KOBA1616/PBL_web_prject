#ifndef WEBSOCKET_VERSION_WEBSOCKET_MANAGER_H
#define WEBSOCKET_VERSION_WEBSOCKET_MANAGER_H

#include <WebSocketsServer.h>
#include <ArduinoJson.h>
#include "MotorController.h"

enum class ConnectionStatus {
    DISCONNECTED,
    CONNECTED,
    RECONNECTING,
    CONNECTION_LOST_PERMANENTLY
};

class WebSocketManager {
public:
    WebSocketManager(MotorController& motorController);
    void begin();
    void loop();
    ConnectionStatus getConnectionStatus();
    void broadcastEmergencyStop(const char* message);
    void notifyHttpActivity(); // Called when HTTP POST activity detected

private:
    // Constants
    static const uint16_t WEBSOCKET_PORT = 81;
    static const uint8_t NO_CONTROLLER = 255;
    static const unsigned long PING_INTERVAL_MS = 5000; // Reduced for faster timeout detection
    static const unsigned long PONG_TIMEOUT_MS = 2000;  // Reduced for faster timeout detection
    static const int MAX_RECONNECT_ATTEMPTS = 3;
    static const unsigned long RECONNECT_INTERVAL_MS = 2000;

    // JSON Keys
    static const char* KEY_ACTION;
    static const char* KEY_STATUS;
    static const char* KEY_ERROR;
    static const char* KEY_X;
    static const char* KEY_Y;
    static const char* KEY_MAX_D;
    static const char* KEY_CALIBRATED;
    static const char* KEY_MOTOR_STATE;
    static const char* KEY_MOTOR_STATE_STR;

    // JSON Action Values
    static const char* ACTION_PING;
    static const char* ACTION_PONG;
    static const char* ACTION_JOYSTICK;
    static const char* ACTION_START;
    static const char* ACTION_STOP;

    // Member variables
    WebSocketsServer websocketsServer_;
    MotorController& motorController_;
    uint8_t controller_num_;
    bool controller_active_;
    unsigned long last_ping_time_;
    unsigned long last_pong_times_[WEBSOCKETS_SERVER_CLIENT_MAX];

    // State variables
    ConnectionStatus connection_status_;
    int reconnection_attempts_;
    unsigned long last_reconnection_time_;
    unsigned long last_http_activity_time_; // Track HTTP POST activity
    static const unsigned long HTTP_TIMEOUT_MS = 5000; // Consider disconnected after 5s of no HTTP activity

    // Event handlers
    void onWebSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length);
    void handleClientConnected(uint8_t num);
    void handleClientDisconnected(uint8_t num);
    void handleTextMessage(uint8_t num, const uint8_t* payload, size_t length);

    // Command processing helpers
    void handleControlAction(uint8_t num, ArduinoJson::JsonObjectConst doc);
    bool checkControlPermission(uint8_t num);

    // Response helpers
    void sendJsonResponse(uint8_t num, ArduinoJson::JsonVariantConst doc);
    void sendErrorResponse(uint8_t num, const char* message);
    void sendStatusResponse(uint8_t num, const char* message);
    void broadcastJsonResponse(ArduinoJson::JsonVariantConst doc);
    void broadcastStatusResponse(const char* message);
    void broadcastSystemStatus(const char* message);

    // Heartbeat
    void checkHeartbeat();
};

#endif // WEBSOCKET_VERSION_WEBSOCKET_MANAGER_H
