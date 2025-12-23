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
const char* WebSocketManager::KEY_STATE_CODE = "state_code";
const char* WebSocketManager::KEY_CONNECTION = "connection";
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
      last_reconnection_time_(0),
      was_calibrating_(false)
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
}

void WebSocketManager::loop() {
    websocketsServer_.loop();
    checkHeartbeat();

    // Check for calibration completion
    bool is_currently_calibrating = motorController_.isCalibrating();
    if (was_calibrating_ && !is_currently_calibrating) {
        // Calibration just completed
        if (motorController_.isCalibrated()) {
            broadcastSystemStatus("キャリブレーション完了。STARTボタンを押して操作を開始してください。");
        }
    }
    was_calibrating_ = is_currently_calibrating;

    // Reconnection timeout handling
    if (connection_status_ == ConnectionStatus::RECONNECTING) {
        unsigned long current_time = millis();
        unsigned long total_elapsed = current_time - last_reconnection_time_;
        
        // Check every RECONNECT_INTERVAL_MS (2 seconds)
        // This creates check points at: 2s, 4s, 6s
        unsigned long next_check_time = RECONNECT_INTERVAL_MS * (reconnection_attempts_ + 1);
        
        if (total_elapsed >= next_check_time) {
            reconnection_attempts_++;

            if (reconnection_attempts_ >= MAX_RECONNECT_ATTEMPTS) {
                connection_status_ = ConnectionStatus::CONNECTION_LOST_PERMANENTLY;
                
                // Execute emergency stop (communication loss - NOT physical button)
                motorController_.emergencyStop();
                
                // Release controller lock
                controller_active_ = false;
                controller_num_ = NO_CONTROLLER;
                
                // Note: broadcastSystemStatus is NOT called here because all clients are disconnected
                // Emergency stop LED will indicate the condition via StatusIndicator
            } else {
                char msg[128];
                sprintf(msg, "再接続を試みています... (%d/%d) - 経過時間: %lu ms", 
                       reconnection_attempts_, MAX_RECONNECT_ATTEMPTS, total_elapsed);
                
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

    // Security Check: Block multiple connections
    // If the system is already connected and has an active controller,
    // we block new connections to prevent interference.
    // We only allow new connections if we are NOT connected (DISCONNECTED, LOST)
    // or if we are actively waiting for a reconnect (RECONNECTING).
    if (connection_status_ == ConnectionStatus::CONNECTED && controller_active_) {
        // Double check this isn't the current controller (unlikely with new socket num)
        if (num != controller_num_) {
            // Logically reject this client
            sendErrorResponse(num, "警告：他の端末が既に使用中です。通信をブロックしました。");

            // We initialize the heartbeat so the server doesn't immediately kill the socket,
            // allowing the error message to go through and the client to potentially stay as a passive viewer
            // (or we could disconnect them, but sending the warning is the priority).
            last_pong_times_[num] = millis();

            // IMPORTANT: Return early to prevent stopping motors or resetting state
            return;
        }
    }

    last_pong_times_[num] = millis();

    // If we were in the process of reconnecting, this new connection is considered a success.
    if (connection_status_ == ConnectionStatus::RECONNECTING) {
        // Reconnection successful
    }
    
    // Clear emergency stop if recovering from CONNECTION_LOST_PERMANENTLY
    if (connection_status_ == ConnectionStatus::CONNECTION_LOST_PERMANENTLY) {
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

    // Send current state back to client
    sendSystemState(num);

    broadcastSystemStatus("サーバーに接続しました。STARTを押して開始してください。");
}

void WebSocketManager::handleClientDisconnected(uint8_t num) {
    last_pong_times_[num] = 0;

    // Check if this was the active controller
    bool was_controller = (controller_active_ && num == controller_num_);
    
    if (was_controller) {
        connection_status_ = ConnectionStatus::RECONNECTING;
        reconnection_attempts_ = 0;
        last_reconnection_time_ = millis(); // Start the timer now
        
        motorController_.setMotorState(MotorState::REDUCED_POWER); // 30% power during reconnection
        
        broadcastStatusResponse("コントローラーとの接続が切れました。再接続を試みます。");
        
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
        // Normal stop: Transition to STOPPED state
        // Joystick input will be ignored until START is pressed again
        motorController_.stopMotors();
        broadcastSystemStatus("モーターは停止しました。再開するにはSTARTを押してください。");
    } else if (strcmp(action, ACTION_START) == 0) {
        // Case 1: Not yet calibrated (first run only). Perform initial calibration.
        if (!motorController_.isCalibrated() && !motorController_.isCalibrating()) {
            motorController_.attach(); // Attach motors before calibration
            motorController_.calibrateESCs();
            was_calibrating_ = true; // Explicitly set flag to track calibration
            broadcastStatusResponse("初回キャリブレーション中です…");
            // Note: Calibration completion message will be sent in loop() when isCalibrating() becomes false
        }
        // Case 2: Calibration in progress - ignore additional START presses
        else if (motorController_.isCalibrating()) {
            // Do nothing - calibration is already in progress
            broadcastStatusResponse("キャリブレーション実行中です。完了までお待ちください…");
        }
        // Case 3: Emergency stop is active. Clear it (1st press) - do NOT resume yet.
        else if (motorController_.getMotorState() == MotorState::EMERGENCY_STOP) {
            motorController_.clearEmergencyStop();
            // Stay in STOPPED state - require 2nd press to resume
            broadcastSystemStatus("緊急停止を解除しました。再度STARTを押して操作を再開してください。");
        }
        // Case 4: Normal start/resume (after calibration or STOP button)
        else {
            motorController_.resume();
            broadcastSystemStatus("モーター制御を開始しました。ジョイスティックで操作できます。");
        }
    }
}

bool WebSocketManager::checkControlPermission(uint8_t num) {
    // If controller is active (including RECONNECTING state), only the controller can send commands
    if (controller_active_ && num != controller_num_) {
        return false; // Another client is in control (or reconnecting)
    }
    
    // If no controller is active, this client can take control
    if (!controller_active_) {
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

// Helper: motor state to machine-readable code
const char* motorStateToCode(MotorState state) {
    switch (state) {
        case MotorState::STOPPED: return "STOPPED";
        case MotorState::RUNNING: return "RUNNING";
        case MotorState::REDUCED_POWER: return "REDUCED";
        case MotorState::EMERGENCY_STOP: return "E_STOP";
        default: return "UNKNOWN";
    }
}

// Helper: connection status to string code
const char* connectionStatusToCode(ConnectionStatus cs) {
    switch (cs) {
        case ConnectionStatus::DISCONNECTED: return "DISC";
        case ConnectionStatus::CONNECTED: return "CONN";
        case ConnectionStatus::RECONNECTING: return "RECON";
        case ConnectionStatus::CONNECTION_LOST_PERMANENTLY: return "LOST";
        default: return "UNK";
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
    doc[KEY_STATE_CODE] = motorStateToCode(state);
    doc[KEY_CONNECTION] = connectionStatusToCode(connection_status_);
    broadcastJsonResponse(doc.as<JsonVariantConst>());
}

// Send a detailed system state to a single client
void WebSocketManager::sendSystemState(uint8_t num) {
    StaticJsonDocument<256> doc;
    MotorState state = motorController_.getMotorState();
    doc[KEY_STATUS] = "現在のシステム状態";
    doc[KEY_CALIBRATED] = motorController_.isCalibrated();
    doc[KEY_MOTOR_STATE] = static_cast<int>(state);
    doc[KEY_MOTOR_STATE_STR] = motorStateToString(state);
    doc[KEY_STATE_CODE] = motorStateToCode(state);
    doc[KEY_CONNECTION] = connectionStatusToCode(connection_status_);
    sendJsonResponse(num, doc.as<JsonVariantConst>());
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
                continue;
            }

            unsigned long time_since_pong = current_time - last_pong_times_[num];
            
            // Timeout detection: No pong received within expected window
            if (time_since_pong > (PING_INTERVAL_MS + PONG_TIMEOUT_MS)) {
                // Force disconnect triggers handleClientDisconnected()
                websocketsServer_.disconnect(num);
            } else {
                sendPingToClient(num);
            }
        }
    }
}
