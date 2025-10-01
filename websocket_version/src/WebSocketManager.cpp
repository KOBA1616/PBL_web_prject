#include "../include/WebSocketManager.h"
#include <ArduinoJson.h>
#include <vector>

// Define static constants
const char* WebSocketManager::KEY_ACTION = "action";
const char* WebSocketManager::KEY_STATUS = "status";
const char* WebSocketManager::KEY_ERROR = "error";
const char* WebSocketManager::KEY_X = "x";
const char* WebSocketManager::KEY_Y = "y";
const char* WebSocketManager::KEY_MAX_D = "max_d";
const char* WebSocketManager::KEY_CALIBRATED = "calibrated";
const char* WebSocketManager::ACTION_PING = "ping";
const char* WebSocketManager::ACTION_PONG = "pong";
const char* WebSocketManager::ACTION_JOYSTICK = "joystick";
const char* WebSocketManager::ACTION_START = "start";
const char* WebSocketManager::ACTION_STOP = "stop";

WebSocketManager::WebSocketManager(MotorController& motorController)
    : websocketsServer_(WEBSOCKET_PORT),
      motorController_(motorController),
      controller_num_(NO_CONTROLLER),
      controller_active_(false),
      last_ping_time_(0) {
    for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) {
        last_pong_times_[i] = 0;
    }
}

void WebSocketManager::begin() {
    websocketsServer_.begin();
    websocketsServer_.onEvent([this](uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
        this->onWebSocketEvent(num, type, payload, length);
    });
    Serial.printf("[WSS] WebSocket server started on port %d.\n", WEBSOCKET_PORT);
}

void WebSocketManager::loop() {
    websocketsServer_.loop();
    checkHeartbeat();
}

void WebSocketManager::onWebSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
    switch (type) {
        case WStype_DISCONNECTED:
            handleClientDisconnected(num);
            break;
        case WStype_CONNECTED:
            handleClientConnected(num);
            break;
        case WStype_TEXT:
            handleTextMessage(num, payload, length);
            break;
        default:
            // Other event types are not handled
            break;
    }
}

void WebSocketManager::handleClientConnected(uint8_t num) {
    IPAddress ip = websocketsServer_.remoteIP(num);
    Serial.printf("[WSS] Client #%u connected from %s\n", num, ip.toString().c_str());
    last_pong_times_[num] = millis();
    sendStatusResponse(num, "サーバーに接続しました");
}

void WebSocketManager::handleClientDisconnected(uint8_t num) {
    Serial.printf("[WSS] Client #%u disconnected.\n", num);
    last_pong_times_[num] = 0;
    if (controller_active_ && num == controller_num_) {
        Serial.println("[WSS] Controller has disconnected. Stopping motors and releasing control.");
        motorController_.stopMotors();
        controller_active_ = false;
        controller_num_ = NO_CONTROLLER;
    }
}

void WebSocketManager::handleTextMessage(uint8_t num, const uint8_t* payload, size_t length) {
    last_pong_times_[num] = millis();

    StaticJsonDocument<256> doc;
    DeserializationError error = deserializeJson(doc, payload, length);

    if (error) {
        sendErrorResponse(num, "Invalid JSON");
        return;
    }

    const char* action = doc[KEY_ACTION];
    if (action == nullptr) {
        sendErrorResponse(num, "Action not specified");
        return;
    }

    if (strcmp(action, ACTION_PONG) == 0) {
        return; // Heartbeat pong, no action needed
    }

    // For all other actions, handle them in a separate function
    handleControlAction(num, doc.as<JsonObjectConst>());
}

void WebSocketManager::handleControlAction(uint8_t num, ArduinoJson::JsonObjectConst doc) {
    const char* action = doc[KEY_ACTION];

    // These actions require exclusive control
    if (strcmp(action, ACTION_JOYSTICK) == 0 || strcmp(action, ACTION_START) == 0 || strcmp(action, ACTION_STOP) == 0) {
        if (!checkControlPermission(num)) {
            sendErrorResponse(num, "他のコントローラーが使用中です。");
            return;
        }
    }

    if (strcmp(action, ACTION_JOYSTICK) == 0) {
        if (doc.containsKey(KEY_X) && doc.containsKey(KEY_Y)) {
            float joystick_x = doc[KEY_X].as<float>();
            float joystick_y = doc[KEY_Y].as<float>();
            float joystick_radius = doc.containsKey(KEY_MAX_D) ? doc[KEY_MAX_D].as<float>() : DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
            motorController_.drive(joystick_x, joystick_y, joystick_radius);
        }
    } else if (strcmp(action, ACTION_START) == 0) {
        Serial.println("[WSS] Received start command.");
        motorController_.calibrateESCs();
        StaticJsonDocument<128> response_doc;
        response_doc[KEY_STATUS] = "キャリブレーション完了。操作可能です。";
        response_doc[KEY_CALIBRATED] = true;
        sendJsonResponse(num, response_doc.as<JsonVariantConst>());
    } else if (strcmp(action, ACTION_STOP) == 0) {
        Serial.println("[WSS] Received stop command.");
        motorController_.stopMotors();
        StaticJsonDocument<128> response_doc;
        response_doc[KEY_STATUS] = "モーターを停止しました。再開するにはSTARTを押してください。";
        response_doc[KEY_CALIBRATED] = false;
        sendJsonResponse(num, response_doc.as<JsonVariantConst>());
    }
}

bool WebSocketManager::checkControlPermission(uint8_t num) {
    if (controller_active_ && num != controller_num_) {
        return false; // Another client is in control
    }
    if (!controller_active_) {
        Serial.printf("[WSS] Client #%u has taken control.\n", num);
        controller_active_ = true;
        controller_num_ = num;
    }
    return true;
}

void WebSocketManager::sendJsonResponse(uint8_t num, ArduinoJson::JsonVariantConst doc) {
    String response;
    serializeJson(doc, response);
    websocketsServer_.sendTXT(num, response);
}

void WebSocketManager::sendErrorResponse(uint8_t num, const char* message) {
    StaticJsonDocument<128> doc;
    doc[KEY_ERROR] = message;
    sendJsonResponse(num, doc.as<JsonVariantConst>());
}

void WebSocketManager::sendStatusResponse(uint8_t num, const char* message) {
    StaticJsonDocument<128> doc;
    doc[KEY_STATUS] = message;
    sendJsonResponse(num, doc.as<JsonVariantConst>());
}

void WebSocketManager::checkHeartbeat() {
    unsigned long current_time = millis();
    if (current_time - last_ping_time_ > PING_INTERVAL_MS) {
        last_ping_time_ = current_time;

        // WebSocketsServer にクライアント列挙APIはないため、last_pong_times_ から推測
        for (uint8_t num = 0; num < WEBSOCKETS_SERVER_CLIENT_MAX; ++num) {
            if (last_pong_times_[num] == 0) continue; // 未使用スロット

            if ((current_time - last_pong_times_[num]) > (PING_INTERVAL_MS + PONG_TIMEOUT_MS)) {
                Serial.printf("[WSS] Client #%u timed out. Disconnecting.\n", num);
                websocketsServer_.disconnect(num);
            } else {
                StaticJsonDocument<32> ping_doc;
                ping_doc[KEY_ACTION] = ACTION_PING;
                sendJsonResponse(num, ping_doc.as<JsonVariantConst>());
            }
        }
    }
}
