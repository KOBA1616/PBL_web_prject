#include "WebSocketManager.h"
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
const char* WebSocketManager::KEY_MOTOR_STATE = "motor_state";
const char* WebSocketManager::KEY_MOTOR_STATE_STR = "motor_state_str";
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
      last_ping_time_(0),
      connection_status_(ConnectionStatus::DISCONNECTED),
      reconnection_attempts_(0),
      last_reconnection_time_(0)
{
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

    if (connection_status_ == ConnectionStatus::RECONNECTING) {
        unsigned long current_time = millis();
        if (current_time - last_reconnection_time_ > RECONNECT_INTERVAL_MS) {
            reconnection_attempts_++;
            last_reconnection_time_ = current_time;

            if (reconnection_attempts_ > MAX_RECONNECT_ATTEMPTS) {
                Serial.println("[WSS] Reconnection failed after max attempts. Triggering E-STOP.");
                connection_status_ = ConnectionStatus::CONNECTION_LOST_PERMANENTLY;
                motorController_.emergencyStop();
                broadcastSystemStatus("再接続に失敗しました。緊急停止します。");
            } else {
                char msg[100];
                sprintf(msg, "接続が切れました。再接続を試みています... (%d/%d)", reconnection_attempts_, MAX_RECONNECT_ATTEMPTS);
                Serial.println(msg);
                broadcastStatusResponse(msg);
            }
        }
    }
}

ConnectionStatus WebSocketManager::getConnectionStatus() {
    return connection_status_;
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

    // If we were in the process of reconnecting, this new connection is considered a success.
    if (connection_status_ == ConnectionStatus::RECONNECTING) {
        Serial.println("[WSS] Reconnection successful.");
    }

    // Reset all connection-related state variables
    connection_status_ = ConnectionStatus::CONNECTED;
    reconnection_attempts_ = 0;
    last_reconnection_time_ = 0;

    // A new connection always requires a fresh START command.
    motorController_.stopMotors();

    // If no one has control, this new client can be the controller.
    // If someone else had control and disconnected, the new client still needs to take control.
    if (!controller_active_ || num != controller_num_) {
        // Let's not grant control automatically. The first action (start/joystick) will claim it.
        // But we do need to reset the old controller if they are the one who disconnected.
        if (controller_active_ && num != controller_num_){
             // A different client has connected. The original controller is now officially gone.
             controller_active_ = false;
             controller_num_ = NO_CONTROLLER;
        }
    }

    broadcastSystemStatus("サーバーに接続しました。STARTを押して開始してください。");
}

void WebSocketManager::handleClientDisconnected(uint8_t num) {
    Serial.printf("[WSS] Client #%u disconnected.\n", num);
    last_pong_times_[num] = 0;

    if (controller_active_ && num == controller_num_) {
        Serial.println("[WSS] Controller has disconnected. Starting reconnection timeout.");
        connection_status_ = ConnectionStatus::RECONNECTING;
        reconnection_attempts_ = 0;
        last_reconnection_time_ = millis(); // Start the timer now
        motorController_.stopMotors(); // Go to a safe, stopped state while waiting
        broadcastStatusResponse("コントローラーとの接続が切れました。再接続を試みます。");

        // We don't release control immediately, we wait for the timeout.
    }

    // Check if any clients are left
    bool is_any_client_connected = false;
    for(int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) {
        if (websocketsServer_.remoteIP(i) != (uint32_t)0) {
            is_any_client_connected = true;
            break;
        }
    }
    if (!is_any_client_connected) {
        connection_status_ = ConnectionStatus::DISCONNECTED;
        // If we were trying to reconnect, but the last client left, we are now fully disconnected.
        reconnection_attempts_ = 0;
        controller_active_ = false;
        controller_num_ = NO_CONTROLLER;
        Serial.println("[WSS] Last client disconnected. Status is now DISCONNECTED.");
        motorController_.stopMotors();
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

    // Exclusive control check
    if (strcmp(action, ACTION_JOYSTICK) == 0 || strcmp(action, ACTION_START) == 0 || strcmp(action, ACTION_STOP) == 0) {
        if (!checkControlPermission(num)) {
            sendErrorResponse(num, "他のコントローラーが使用中です。");
            return;
        }
    }

    if (strcmp(action, ACTION_JOYSTICK) == 0) {
        if (motorController_.getMotorState() != MotorState::EMERGENCY_STOP) {
            float joystick_x = doc[KEY_X].as<float>();
            float joystick_y = doc[KEY_Y].as<float>();
            float joystick_radius = doc.containsKey(KEY_MAX_D) ? doc[KEY_MAX_D].as<float>() : DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
            motorController_.drive(joystick_x, joystick_y, joystick_radius);

            // 走行中・旋回中の状態をブロードキャスト
            if (abs(joystick_x) > abs(joystick_y)) {
                broadcastSystemStatus("旋回中");
            } else {
                broadcastSystemStatus("走行中");
            }
        }
    } else if (strcmp(action, ACTION_STOP) == 0) {
        Serial.println("[WSS] Received stop command.");
        motorController_.stopMotors(); // Normal stop, not emergency
        broadcastSystemStatus("モーターは停止しました。再開するにはSTARTを押してください。");
    } else if (strcmp(action, ACTION_START) == 0) {
        // Case 1: Emergency stop is active. Clear it without recalibrating.
        if (motorController_.getMotorState() == MotorState::EMERGENCY_STOP) {
            Serial.println("[WSS] Start received to clear E-STOP.");
            motorController_.clearEmergencyStop();
            broadcastSystemStatus("緊急停止を解除しました。再度STARTを押して操作を再開してください。");
        }
        // Case 2: Not yet calibrated (first run). Perform initial calibration.
        else if (!motorController_.isCalibrated()) {
            Serial.println("[WSS] Start received for initial calibration.");
            broadcastStatusResponse("キャリブレーション中です…");
            motorController_.calibrateESCs(); // This also sets the LED to solid ON.
            broadcastSystemStatus("キャリブレーション完了。操作可能です。");
        }
        // Case 3: Calibrated and stopped. Resume operation.
        else {
            Serial.println("[WSS] Start received to resume operation.");
            motorController_.resume(); // This sets state to RUNNING and LED to ON.
            broadcastSystemStatus("操作を再開しました。");
        }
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

void WebSocketManager::broadcastJsonResponse(ArduinoJson::JsonVariantConst doc) {
    String response;
    serializeJson(doc, response);
    websocketsServer_.broadcastTXT(response);
}

void WebSocketManager::broadcastStatusResponse(const char* message) {
    StaticJsonDocument<128> doc;
    doc[KEY_STATUS] = message;
    broadcastJsonResponse(doc.as<JsonVariantConst>());
}

// Helper to convert motor state to a string
const char* motorStateToString(MotorState state) {
    switch (state) {
        case MotorState::STOPPED: return "停止中";
        case MotorState::RUNNING: return "運転中";
        case MotorState::REDUCED_POWER: return "低出力運転中 (再接続待機)";
        case MotorState::EMERGENCY_STOP: return "緊急停止中";
        default: return "不明";
    }
}

// Broadcasts a detailed system status to all clients
void WebSocketManager::broadcastSystemStatus(const char* message) {
    StaticJsonDocument<256> doc;
    MotorState state = motorController_.getMotorState();
    doc[KEY_STATUS] = message;
    doc[KEY_CALIBRATED] = motorController_.isCalibrated();
    doc[KEY_MOTOR_STATE] = static_cast<int>(state);
    doc[KEY_MOTOR_STATE_STR] = motorStateToString(state);
    broadcastJsonResponse(doc.as<JsonVariantConst>());
}

void WebSocketManager::broadcastEmergencyStop(const char* message) {
    StaticJsonDocument<256> doc;
    doc[KEY_STATUS] = message;
    doc[KEY_CALIBRATED] = motorController_.isCalibrated();
    doc[KEY_MOTOR_STATE] = static_cast<int>(MotorState::EMERGENCY_STOP);
    doc[KEY_MOTOR_STATE_STR] = "物理ボタンによる緊急停止";
    broadcastJsonResponse(doc.as<JsonVariantConst>());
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
