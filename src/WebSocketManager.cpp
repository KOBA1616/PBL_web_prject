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
        unsigned long elapsed = current_time - last_reconnection_time_;
        
        if (elapsed > RECONNECT_INTERVAL_MS) {
            reconnection_attempts_++;
            last_reconnection_time_ = current_time;

            Serial.printf("[WSS] Reconnection attempt %d/%d (elapsed: %lu ms)\n", 
                         reconnection_attempts_, MAX_RECONNECT_ATTEMPTS, elapsed);

            if (reconnection_attempts_ >= MAX_RECONNECT_ATTEMPTS) {
                Serial.println("[WSS] Reconnection failed after 3 attempts (6 sec). Triggering E-STOP.");
                connection_status_ = ConnectionStatus::CONNECTION_LOST_PERMANENTLY;
                Serial.printf("[WSS] Connection status set to: %d (CONNECTION_LOST_PERMANENTLY)\\n", 
                             static_cast<int>(connection_status_));
                
                // Emergency stop: Sets motor state to EMERGENCY_STOP and stops all motors (1100μs)
                motorController_.emergencyStop();
                Serial.println("[WSS] Emergency stop executed. Motors entering decay mode.");
                Serial.printf("[WSS] Motor state after emergencyStop(): %d (should be 3 for EMERGENCY_STOP)\\n",
                             static_cast<int>(motorController_.getMotorState()));
                
                // Release controller lock - allow new connections to take control after emergency clear
                controller_active_ = false;
                controller_num_ = NO_CONTROLLER;
                
                // Note: broadcastSystemStatus is NOT called here because all clients are disconnected
                // Emergency stop LED will indicate the condition via StatusIndicator
            } else {
                char msg[100];
                sprintf(msg, "接続が切れました。再接続を試みています... (%d/%d)", reconnection_attempts_, MAX_RECONNECT_ATTEMPTS);
                Serial.println(msg);
                // Only broadcast if there are other connected clients (non-controller)
                if (websocketsServer_.connectedClients(0) > 0) {
                    broadcastStatusResponse(msg);
                }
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
    
    // Clear emergency stop if recovering from CONNECTION_LOST_PERMANENTLY
    if (connection_status_ == ConnectionStatus::CONNECTION_LOST_PERMANENTLY) {
        Serial.println("[WSS] Recovering from connection loss. Clearing emergency stop.");
        motorController_.clearEmergencyStop();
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

    // Check if this was the active controller
    bool was_controller = (controller_active_ && num == controller_num_);
    
    Serial.printf("[WSS] Disconnect analysis: controller_active_=%d, controller_num_=%d, was_controller=%d\n", 
                  controller_active_, controller_num_, was_controller);
    
    if (was_controller) {
        Serial.println("[WSS] Controller has disconnected. Starting reconnection timeout.");
        connection_status_ = ConnectionStatus::RECONNECTING;
        reconnection_attempts_ = 0;
        last_reconnection_time_ = millis(); // Start the timer now
        motorController_.setMotorState(MotorState::REDUCED_POWER); // 30% power during reconnection
        broadcastStatusResponse("コントローラーとの接続が切れました。再接続を試みます。");
        
        Serial.printf("[WSS] State set to RECONNECTING. Timer started at %lu\n", last_reconnection_time_);
        
        // IMPORTANT: Do NOT check for other clients here if controller disconnected
        // We must maintain RECONNECTING state for the timeout mechanism to work
        // The timeout will trigger emergency stop after 6 seconds
        return; // Exit early to prevent state overwrite
    }

    // Check if any clients are left (only if non-controller disconnected)
    bool is_any_client_connected = false;
    for(int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) {
        if (websocketsServer_.remoteIP(i) != (uint32_t)0) {
            is_any_client_connected = true;
            break;
        }
    }
    
    if (!is_any_client_connected && connection_status_ != ConnectionStatus::RECONNECTING) {
        // All clients disconnected and we're not waiting for reconnection
        connection_status_ = ConnectionStatus::DISCONNECTED;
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
        // Note: This path is for WebSocket control (legacy)
        // Current implementation uses HTTP POST via WebServerManager
        
        // Reject joystick input during reconnection (REDUCED_POWER state)
        // The last joystick input is maintained at 30% power automatically
        if (connection_status_ == ConnectionStatus::RECONNECTING) {
            sendErrorResponse(num, "再接続中はジョイスティック操作できません。");
            return;
        }
        
        if (motorController_.getMotorState() != MotorState::EMERGENCY_STOP) {
            float joystick_x = doc[KEY_X].as<float>();
            float joystick_y = doc[KEY_Y].as<float>();
            float joystick_radius = doc.containsKey(KEY_MAX_D) ? doc[KEY_MAX_D].as<float>() : MotorController::DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
            motorController_.drive(joystick_x, joystick_y, joystick_radius);
        }
    } else if (strcmp(action, ACTION_STOP) == 0) {
        Serial.println("[WSS] Received stop command.");
        // Normal stop: Transition to STOPPED state
        // Joystick input will be ignored until START is pressed again
        motorController_.stopMotors();
        broadcastSystemStatus("モーターは停止しました。再開するにはSTARTを押してください。");
    } else if (strcmp(action, ACTION_START) == 0) {
        // Case 1: Not yet calibrated (first run only). Perform initial calibration.
        if (!motorController_.isCalibrated()) {
            Serial.println("[WSS] Start received for initial calibration.");
            broadcastStatusResponse("初回キャリブレーション中です…");
            motorController_.calibrateESCs();
            broadcastSystemStatus("キャリブレーション完了。操作可能です。");
        }
        // Case 2: Emergency stop is active. Clear it (1st press) - do NOT resume yet.
        else if (motorController_.getMotorState() == MotorState::EMERGENCY_STOP) {
            Serial.println("[WSS] Start received to clear E-STOP (1st press).");
            motorController_.clearEmergencyStop();
            // Stay in STOPPED state - require 2nd press to resume
            broadcastSystemStatus("緊急停止を解除しました。再度STARTを押して操作を再開してください。");
        }
        // Case 3: Stopped (including after E-STOP clear). Resume operation (2nd press).
        else {
            Serial.println("[WSS] Start received to resume operation.");
            motorController_.resume();
            broadcastSystemStatus("操作を再開しました。");
        }
    }
}

bool WebSocketManager::checkControlPermission(uint8_t num) {
    // If controller is active (including RECONNECTING state), only the controller can send commands
    if (controller_active_ && num != controller_num_) {
        Serial.printf("[WSS] Client #%u denied: Controller #%u is active (status=%d)\n", 
                      num, controller_num_, static_cast<int>(connection_status_));
        return false; // Another client is in control (or reconnecting)
    }
    
    // If no controller is active, this client can take control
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


void WebSocketManager::sendPingToClient(uint8_t num) {
    websocketsServer_.sendPing(num);
}

void WebSocketManager::checkHeartbeat() {
    unsigned long current_time = millis();
    if (current_time - last_ping_time_ > PING_INTERVAL_MS) {
        last_ping_time_ = current_time;

        // Iterate through all possible client slots
        for (uint8_t num = 0; num < WEBSOCKETS_SERVER_CLIENT_MAX; ++num) {
            if (last_pong_times_[num] == 0) continue; // Unused slot

            unsigned long time_since_pong = current_time - last_pong_times_[num];
            
            if (time_since_pong > (PING_INTERVAL_MS + PONG_TIMEOUT_MS)) {
                Serial.printf("[WSS] Client #%u timed out (no response for %lu ms). Disconnecting.\n", 
                             num, time_since_pong);
                websocketsServer_.disconnect(num);
            } else {
                sendPingToClient(num);
                Serial.printf("[WSS] PING sent to client #%u (last pong: %lu ms ago)\n", 
                             num, time_since_pong);
            }
        }
    }
}
