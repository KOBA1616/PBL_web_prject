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
    Serial.println("[HTTP] HTTP server started for serving web files.");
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
    Serial.println("[HTTP] Root page accessed - HTTP connection established");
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
                if (!motorController_.isCalibrated()) {
                    Serial.println("[HTTP] Starting calibration...");
                    motorController_.calibrateESCs();
                    server_.send(200, "application/json", "{\"status\":\"キャリブレーション完了。WebSocket接続後にSTARTを押してください。\",\"calibrated\":true,\"motor_state\":0}");
                } else {
                    server_.send(200, "application/json", "{\"status\":\"既にキャリブレーション済みです。\",\"calibrated\":true,\"motor_state\":0}");
                }
            } else if (strcmp(action, "start") == 0) {
                if (!motorController_.isCalibrated()) {
                    Serial.println("[HTTP] Cannot start - not calibrated");
                    server_.send(400, "application/json", "{\"status\":\"エラー: キャリブレーションが必要です\",\"calibrated\":false,\"motor_state\":0}");
                } else if (motorController_.getMotorState() == MotorState::EMERGENCY_STOP) {
                    Serial.println("[HTTP] Clearing emergency stop...");
                    motorController_.clearEmergencyStop();
                    server_.send(200, "application/json", "{\"status\":\"緊急停止を解除しました。再度STARTを押してください。\",\"calibrated\":true,\"motor_state\":0}");
                } else {
                    Serial.println("[HTTP] Resuming operation...");
                    motorController_.resume();
                    server_.send(200, "application/json", "{\"status\":\"操作を再開しました。\",\"calibrated\":true,\"motor_state\":1}");
                }
            } else if (strcmp(action, "stop") == 0) {
                Serial.println("[HTTP] Stopping motors...");
                motorController_.stopMotors();
                server_.send(200, "application/json", "{\"status\":\"モーターは停止しました。再開するにはSTARTを押してください。\",\"calibrated\":true,\"motor_state\":0}");
            } else if (strcmp(action, "status") == 0) {
                // Status check request
                Serial.println("[HTTP] Status check requested");
                StaticJsonDocument<256> statusDoc;
                statusDoc["calibrated"] = motorController_.isCalibrated();
                statusDoc["motor_state"] = static_cast<int>(motorController_.getMotorState());
                
                if (motorController_.isCalibrated()) {
                    if (motorController_.getMotorState() == MotorState::RUNNING) {
                        statusDoc["status"] = "運転中です。";
                    } else if (motorController_.getMotorState() == MotorState::EMERGENCY_STOP) {
                        statusDoc["status"] = "緊急停止中です。STARTを押して解除してください。";
                    } else {
                        statusDoc["status"] = "操作可能です。STARTを押して開始してください。";
                    }
                } else {
                    statusDoc["status"] = "STARTを押してキャリブレーションを実行してください。";
                }
                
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
