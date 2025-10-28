#ifndef WEBSOCKET_VERSION_WEBSOCKET_MANAGER_H
#define WEBSOCKET_VERSION_WEBSOCKET_MANAGER_H

#include <WebSocketsServer.h>
#include <ArduinoJson.h>
#include "MotorController.h"
#include "SystemState.h"  // Use unified state definitions

class WebSocketManager {
public:
    WebSocketManager(MotorController& motorController);
    void begin();
    void loop();
    ConnectionStatus getConnectionStatus();
    void broadcastEmergencyStop(const char* message);

private:
    // Constants
    static constexpr uint16_t WEBSOCKET_PORT = 81;
    static constexpr uint8_t NO_CONTROLLER = 255;
    static constexpr unsigned long PING_INTERVAL_MS = 1000; // Very fast heartbeat (1 second) for quick disconnect detection
    static constexpr unsigned long PONG_TIMEOUT_MS = 500;   // 0.5 second timeout for response
    static constexpr int MAX_RECONNECT_ATTEMPTS = 2;        // Reduced to 2 attempts for faster emergency stop
    static constexpr unsigned long RECONNECT_INTERVAL_MS = 1000; // 1 second between reconnect attempts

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
    static const char* KEY_STATE_CODE;
    static const char* KEY_CONNECTION;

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
    bool was_calibrating_; // Track previous calibration state to detect completion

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
    void sendSystemState(uint8_t num); // Send full system state to a single client

    // Heartbeat
    void checkHeartbeat();
    void sendPingToClient(uint8_t num);
};

#endif // WEBSOCKET_VERSION_WEBSOCKET_MANAGER_H
