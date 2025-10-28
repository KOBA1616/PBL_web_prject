#include "WebServerManager.h"
#include "WebSocketManager.h"
#include <ArduinoJson.h>

WebServerManager::WebServerManager(MotorController& motorController) 
    : server_(80), motorController_(motorController), webSocketManager_(nullptr), http_accessed_(false) {
}

bool WebServerManager::hasHttpAccess() const {
    return http_accessed_;
}

void WebServerManager::setWebSocketManager(WebSocketManager* wsManager) {
    webSocketManager_ = wsManager;
}

void WebServerManager::begin() {
    setupRoutes();
    server_.begin();
}

void WebServerManager::handleClient() {
    server_.handleClient();
}

void WebServerManager::setupRoutes() {
    server_.on("/", HTTP_GET, [this]() { this->handleRoot(); });
    server_.on("/control", HTTP_POST, [this]() { this->handleControl(); });
    server_.onNotFound([this]() { this->handleNotFound(); });
}

void WebServerManager::handleRoot() {
    http_accessed_ = true;  // Mark that HTTP access has occurred
    String html = webContentManager_.getCompleteHTML();
    server_.send(200, "text/html; charset=utf-8", html);
}

void WebServerManager::handleControl() {
    if (server_.hasArg("plain")) {
        String body = server_.arg("plain");
        StaticJsonDocument<256> doc;
        DeserializationError error = deserializeJson(doc, body);
        
        if (error) {
            server_.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
            return;
        }
        
        // Check if this is joystick coordinate data
        if (doc.containsKey("x") && doc.containsKey("y")) {
            // Check if we're in reconnecting state (if WebSocket manager is available)
            if (webSocketManager_ != nullptr) {
                ConnectionStatus conn_status = webSocketManager_->getConnectionStatus();
                if (conn_status == ConnectionStatus::RECONNECTING) {
                    server_.send(403, "application/json", "{\"error\":\"再接続中はジョイスティック操作できません。\"}");
                    return;
                }
            }
            
            float x = doc["x"].as<float>();
            float y = doc["y"].as<float>();
            const char* zone = doc.containsKey("zone") ? doc["zone"].as<const char*>() : "";
            
            // Normalize from -100...100 to actual joystick coordinates
            float joystick_x = x;
            float joystick_y = y;
            float joystick_radius = 100.0; // Normalized range
            
            motorController_.drive(joystick_x, joystick_y, joystick_radius, zone);
            
            server_.send(200, "application/json", "{\"status\":\"Coordinates processed\"}");
        } else if (doc.containsKey("action")) {
            // Handle action commands (start, stop, calibrate)
            const char* action = doc["action"].as<const char*>();
            
            if (strcmp(action, "calibrate") == 0) {
                // Explicit calibration request (HTTP only, used on first run)
                // 実際には MotorController 側で非同期キャリブレーションを開始し、完了は後で通知される
                if (!motorController_.isCalibrated()) {
                    motorController_.calibrateESCs();
                    // 進行中として通知（完了はWebSocketManager::loop()で検出しブロードキャスト）
                    server_.send(200, "application/json", "{\"status\":\"初回キャリブレーション中です…\",\"calibrated\":false,\"motor_state\":0,\"state_code\":\"CALIBRATING\"}");
                } else {
                    server_.send(200, "application/json", "{\"status\":\"既にキャリブレーション済みです。\",\"calibrated\":true,\"motor_state\":0,\"state_code\":\"STOPPED\"}");
                }
            } else if (strcmp(action, "start") == 0) {
                if (!motorController_.isCalibrated()) {
                    server_.send(400, "application/json", "{\"status\":\"エラー: キャリブレーションが必要です\",\"calibrated\":false,\"motor_state\":0}");
                } else if (motorController_.getMotorState() == MotorState::EMERGENCY_STOP) {
                    motorController_.clearEmergencyStop();
                    server_.send(200, "application/json", "{\"status\":\"緊急停止を解除しました。再度STARTを押してください。\",\"calibrated\":true,\"motor_state\":0}");
                } else {
                    motorController_.resume();
                    server_.send(200, "application/json", "{\"status\":\"操作を再開しました。\",\"calibrated\":true,\"motor_state\":1}");
                }
            } else if (strcmp(action, "stop") == 0) {
                motorController_.stopMotors();
                server_.send(200, "application/json", "{\"status\":\"モーターは停止しました。再開するにはSTARTを押してください。\",\"calibrated\":true,\"motor_state\":0}");
            } else if (strcmp(action, "status") == 0) {
                // Status check request
                StaticJsonDocument<256> statusDoc;
                statusDoc["calibrated"] = motorController_.isCalibrated();
                statusDoc["motor_state"] = static_cast<int>(motorController_.getMotorState());
                // キャリブレーション進行中の明示
                if (motorController_.isCalibrating()) {
                    statusDoc["status"] = "キャリブレーション実行中です。完了までお待ちください…";
                    statusDoc["state_code"] = "CALIBRATING";
                } else if (motorController_.isCalibrated()) {
                    if (motorController_.getMotorState() == MotorState::RUNNING) {
                        statusDoc["status"] = "運転中です。";
                        statusDoc["state_code"] = "RUNNING";
                    } else if (motorController_.getMotorState() == MotorState::EMERGENCY_STOP) {
                        statusDoc["status"] = "緊急停止中です。STARTを押して解除してください。";
                        statusDoc["state_code"] = "E_STOP";
                    } else {
                        statusDoc["status"] = "操作可能です。STARTを押して開始してください。";
                        statusDoc["state_code"] = "STOPPED";
                    }
                } else {
                    statusDoc["status"] = "STARTを押してキャリブレーションを実行してください。";
                    statusDoc["state_code"] = "NOT_CALIBRATED";
                }

                // 任意: WebSocket接続状態を付加（設定済みの場合）
                if (webSocketManager_ != nullptr) {
                    ConnectionStatus cs = webSocketManager_->getConnectionStatus();
                    const char* conn = "UNK";
                    switch (cs) {
                        case ConnectionStatus::DISCONNECTED: conn = "DISC"; break;
                        case ConnectionStatus::CONNECTED: conn = "CONN"; break;
                        case ConnectionStatus::RECONNECTING: conn = "RECON"; break;
                        case ConnectionStatus::CONNECTION_LOST_PERMANENTLY: conn = "LOST"; break;
                    }
                    statusDoc["connection"] = conn;
                }

                // 人が読める文字列も付加
                const char* mstr = "不明";
                switch (motorController_.getMotorState()) {
                    case MotorState::STOPPED: mstr = "停止中"; break;
                    case MotorState::RUNNING: mstr = "運転中"; break;
                    case MotorState::REDUCED_POWER: mstr = "低出力運転中 (再接続待機)"; break;
                    case MotorState::EMERGENCY_STOP: mstr = "緊急停止中"; break;
                }
                statusDoc["motor_state_str"] = mstr;
                
                String response;
                serializeJson(statusDoc, response);
                server_.send(200, "application/json", response);
            } else {
                server_.send(400, "application/json", "{\"error\":\"Unknown action\"}");
            }
        } else {
            server_.send(400, "application/json", "{\"error\":\"Missing required fields\"}");
        }
    } else {
        server_.send(400, "application/json", "{\"error\":\"No data received\"}");
    }
}

void WebServerManager::handleNotFound() {
    server_.send(404, "text/plain", "File Not Found");
}
