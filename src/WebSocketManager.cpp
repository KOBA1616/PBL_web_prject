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

    // Reconnection timeout handling
    if (connection_status_ == ConnectionStatus::RECONNECTING) {
        unsigned long current_time = millis();
        unsigned long total_elapsed = current_time - last_reconnection_time_;
        
        // Check every RECONNECT_INTERVAL_MS (2 seconds)
        // This creates check points at: 2s, 4s, 6s
        unsigned long next_check_time = RECONNECT_INTERVAL_MS * (reconnection_attempts_ + 1);
        
        if (total_elapsed >= next_check_time) {
            reconnection_attempts_++;

            Serial.printf("[WSS] ===== RECONNECTION CHECK POINT =====\n");
            Serial.printf("[WSS] Attempt: %d/%d\n", reconnection_attempts_, MAX_RECONNECT_ATTEMPTS);
            Serial.printf("[WSS] Total elapsed: %lu ms\n", total_elapsed);
            Serial.printf("[WSS] Started at: %lu ms, Current: %lu ms\n", last_reconnection_time_, current_time);

            if (reconnection_attempts_ >= MAX_RECONNECT_ATTEMPTS) {
                Serial.println("[WSS] ========================================");
                Serial.println("[WSS] ===== EMERGENCY STOP TRIGGERED =====");
                Serial.println("[WSS] ========================================");
                Serial.printf("[WSS] Reason: Reconnection timeout after %lu ms\n", total_elapsed);
                Serial.printf("[WSS] Max attempts (%d) exceeded\n", MAX_RECONNECT_ATTEMPTS);
                
                connection_status_ = ConnectionStatus::CONNECTION_LOST_PERMANENTLY;
                Serial.printf("[WSS] Connection status: %d -> %d (CONNECTION_LOST_PERMANENTLY)\n",
                             static_cast<int>(ConnectionStatus::RECONNECTING),
                             static_cast<int>(connection_status_));
                
                // Execute emergency stop (communication loss - NOT physical button)
                Serial.println("[WSS] Calling motorController_.emergencyStop() for communication loss...");
                motorController_.emergencyStop();
                Serial.println("[WSS] Emergency stop executed. Motors entering decay mode.");
                Serial.printf("[WSS] Motor state after emergencyStop(): %d (3=EMERGENCY_STOP)\n",
                             static_cast<int>(motorController_.getMotorState()));
                Serial.printf("[WSS] Physical emergency latched: %s (should be false)\n",
                             motorController_.isPhysicalEmergencyLatched() ? "true" : "false");
                
                // Release controller lock
                controller_active_ = false;
                controller_num_ = NO_CONTROLLER;
                Serial.println("[WSS] Controller lock released.");
                Serial.println("[WSS] ===== LED CHECK =====");
                Serial.println("[WSS] Expected LED state:");
                Serial.println("[WSS]   - Emergency LED (Red): ON (solid)");
                Serial.println("[WSS]   - Communication LED (White): BLINKING");
                Serial.println("[WSS]   - Motor LED (White): OFF");
                Serial.println("[WSS] ========================================");
                
                // Note: broadcastSystemStatus is NOT called here because all clients are disconnected
                // Emergency stop LED will indicate the condition via StatusIndicator
            } else {
                char msg[128];
                sprintf(msg, "再接続を試みています... (%d/%d) - 経過時間: %lu ms", 
                       reconnection_attempts_, MAX_RECONNECT_ATTEMPTS, total_elapsed);
                Serial.println(msg);
                
                // Only broadcast if there are other connected clients (non-controller)
                bool has_other_clients = false;
                for(int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; i++) {
                    if (websocketsServer_.remoteIP(i) != (uint32_t)0) {
                        has_other_clients = true;
                        break;
                    }
                }
                
                if (has_other_clients) {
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
    Serial.printf("[WSS] ===== CLIENT DISCONNECTED =====\n");
    Serial.printf("[WSS] Client #%u disconnected\n", num);
    last_pong_times_[num] = 0;

    // Check if this was the active controller
    bool was_controller = (controller_active_ && num == controller_num_);
    
    Serial.printf("[WSS] Disconnect analysis:\n");
    Serial.printf("[WSS]   - controller_active: %d\n", controller_active_);
    Serial.printf("[WSS]   - controller_num: %d\n", controller_num_);
    Serial.printf("[WSS]   - was_controller: %d\n", was_controller);
    Serial.printf("[WSS]   - current status: %d\n", static_cast<int>(connection_status_));
    
    if (was_controller) {
        Serial.println("[WSS] >>> CONTROLLER DISCONNECTED <<<");
        Serial.println("[WSS] Starting reconnection timeout sequence");
        
        connection_status_ = ConnectionStatus::RECONNECTING;
        reconnection_attempts_ = 0;
        last_reconnection_time_ = millis(); // Start the timer now
        
        Serial.printf("[WSS] Reconnection timer started at: %lu ms\n", last_reconnection_time_);
        Serial.printf("[WSS] Timeout will occur at: %lu ms (6 seconds)\n", 
                     last_reconnection_time_ + (RECONNECT_INTERVAL_MS * MAX_RECONNECT_ATTEMPTS));
        
        motorController_.setMotorState(MotorState::REDUCED_POWER); // 30% power during reconnection
        Serial.printf("[WSS] Motor state set to: %d (REDUCED_POWER)\n", 
                     static_cast<int>(MotorState::REDUCED_POWER));
        
        broadcastStatusResponse("コントローラーとの接続が切れました。再接続を試みます。");
        
        // IMPORTANT: Do NOT check for other clients here if controller disconnected
        // We must maintain RECONNECTING state for the timeout mechanism to work
        // The timeout will trigger emergency stop after 6 seconds
        Serial.println("[WSS] =====================================\n");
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
            // Check if client slot is actually in use (verify by remote IP)
            if (websocketsServer_.remoteIP(num) == (uint32_t)0) {
                last_pong_times_[num] = 0; // Reset unused slot
                continue;
            }

            // Initialize tracking for new connections (first heartbeat)
            if (last_pong_times_[num] == 0) {
                last_pong_times_[num] = current_time;
                sendPingToClient(num);
                Serial.printf("[WSS] New client #%u detected, starting heartbeat tracking\n", num);
                continue;
            }

            unsigned long time_since_pong = current_time - last_pong_times_[num];
            
            // Timeout detection: No pong received within expected window
            if (time_since_pong > (PING_INTERVAL_MS + PONG_TIMEOUT_MS)) {
                Serial.printf("[WSS] ===== CLIENT TIMEOUT DETECTED =====\n");
                Serial.printf("[WSS] Client #%u heartbeat timeout (%lu ms). Force disconnecting.\n", 
                             num, time_since_pong);
                Serial.printf("[WSS] Expected response within: %lu ms\n", PING_INTERVAL_MS + PONG_TIMEOUT_MS);
                
                // Force disconnect triggers handleClientDisconnected()
                websocketsServer_.disconnect(num);
            } else {
                sendPingToClient(num);
                Serial.printf("[WSS] PING sent to client #%u (last pong: %lu ms ago)\n", 
                             num, time_since_pong);
            }
        }
    }
}
