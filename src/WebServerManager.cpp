#include "WebServerManager.h"
#include <ArduinoJson.h> // ArduinoJsonライブラリをインクルード

WebServerManager::WebServerManager(MotorController& motorController)
    : server_(80), motorController_(motorController),
      currentControllerIP_(""),
      lastActivityTime_(0),
      isControllerActive_(false),
      lastMotorState_(false),
      lastConnectionCheck_(0) {
}

void WebServerManager::begin() {
    setupRoutes();
    server_.begin();
    Serial.println("[WEB] HTTP server started.");
}

void WebServerManager::handleClient() {
    server_.handleClient();
    
    // ★追加: 定期的な接続チェックとSTOP自動送信
    checkConnectionAndAutoStop();
}

void WebServerManager::setupRoutes() {
    server_.on("/", HTTP_GET, [this]() { this->handleRoot(); });
    server_.on("/control", HTTP_POST, [this]() { this->handleControl(); });
    server_.on("/log", HTTP_POST, [this]() { this->handleLogError(); });
    // Add other routes here if needed
}

void WebServerManager::handleRoot() {
    String clientIP = server_.client().remoteIP().toString();
    
    // コントローラーのタイムアウトチェック
    unsigned long currentTime = millis();
    if (isControllerActive_ && (currentTime - lastActivityTime_ > CONTROLLER_TIMEOUT_MS)) {
        Serial.printf("[WEB] Controller timeout. Releasing controller: %s\n", currentControllerIP_.c_str());
        releaseController();
    }
    
    String html = webContentManager_.getCompleteHTML();
    
    // 現在他のデバイスが制御中かチェック
    if (isControllerActive_ && !isCurrentController(clientIP)) {
        // 他のデバイスが制御中の場合、使用中メッセージを表示
        html.replace("<!-- DEVICE_STATUS_INJECTION -->", 
                     "<div id='device-busy-warning' style='position: fixed; top: 50%; left: 50%; transform: translate(-50%, -50%); "
                     "background: rgba(255, 0, 0, 0.9); color: white; padding: 20px; border-radius: 10px; "
                     "font-size: 18px; text-align: center; z-index: 9999; font-weight: bold;'>"
                     "現在他デバイスが使用中。<br>操作できません。<br><br>"
                     "<small>制御中デバイス: " + currentControllerIP_ + "</small></div>"
                     "<style>#joystick-container, #control-buttons { pointer-events: none; opacity: 0.3; }</style>");
        Serial.printf("[WEB] Device busy response sent to: %s (controller: %s)\n", clientIP.c_str(), currentControllerIP_.c_str());
    } else {
        // 利用可能な場合の通常のHTMLにデバイス制御スクリプトを追加
        html.replace("<!-- DEVICE_STATUS_INJECTION -->", 
                     "<script>"
                     "let deviceIP = '" + clientIP + "';"
                     "let isController = " + (isCurrentController(clientIP) ? "true" : "false") + ";"
                     "console.log('Device IP:', deviceIP, 'Is Controller:', isController);"
                     "</script>");
    }
      server_.send(200, "text/html; charset=utf-8", html);
    Serial.printf("[WEB] Served complete HTML (%d bytes) to %s with UTF-8 encoding\n", html.length(), clientIP.c_str());
}

void WebServerManager::handleControl() {
    if (server_.method() != HTTP_POST) {
        server_.send(405, "text/plain", "Method Not Allowed");
        Serial.println("[WEB] /control - Method Not Allowed");
        return;
    }

    String clientIP = server_.client().remoteIP().toString();
    unsigned long currentTime = millis();
    
    // コントローラーのタイムアウトチェック
    if (isControllerActive_ && (currentTime - lastActivityTime_ > CONTROLLER_TIMEOUT_MS)) {
        Serial.printf("[WEB] Controller timeout. Releasing controller: %s\n", currentControllerIP_.c_str());
        releaseController();
    }

    String body = server_.arg("plain");
    StaticJsonDocument<256> doc;
    DeserializationError error = deserializeJson(doc, body);    if (error) {
        StaticJsonDocument<128> errorResponseDoc;
        errorResponseDoc["status"] = "Invalid JSON";
        errorResponseDoc["error"] = true;
        errorResponseDoc["calibrated"] = motorController_.isCalibrated();
        errorResponseDoc["device_busy"] = false;
        String errorResponseString;
        serializeJson(errorResponseDoc, errorResponseString);
        server_.send(400, "application/json; charset=utf-8", errorResponseString);
        Serial.printf("[WEB] /control - Invalid JSON received from %s: %s\n", clientIP.c_str(), error.c_str());
        return;
    }

    const char* action = doc["action"];
    String responseMessage;
    int httpStatusCode = 200;
    StaticJsonDocument<256> responseDoc;    if (action == nullptr) {
        responseDoc["status"] = "Unknown action";
        responseDoc["error"] = true;
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["device_busy"] = false;
        serializeJson(responseDoc, responseMessage);
        server_.send(400, "application/json; charset=utf-8", responseMessage);
        Serial.printf("[WEB] /control - Unknown action (null) from %s\n", clientIP.c_str());
        return;
    }

    Serial.printf("[WEB] /control - Action: %s from %s\n", action, clientIP.c_str());

    // ★重要: 制御権チェック（ping以外の全アクションに適用）
    if (strcmp(action, "ping") != 0) {        if (!canBecomeController(clientIP)) {
            // 他のデバイスが制御中の場合
            responseDoc["status"] = "現在他デバイスが使用中。操作できません。";
            responseDoc["error"] = true;
            responseDoc["device_busy"] = true;
            responseDoc["current_controller"] = currentControllerIP_;
            responseDoc["calibrated"] = motorController_.isCalibrated();
            responseDoc["motors_enabled"] = false;
            serializeJson(responseDoc, responseMessage);
            server_.send(423, "application/json; charset=utf-8", responseMessage); // 423 Locked
            Serial.printf("[WEB] Device busy response sent to %s (controller: %s)\n", clientIP.c_str(), currentControllerIP_.c_str());
            return;
        }
        
        // 制御権を取得/更新
        setCurrentController(clientIP);
    }    // ★修正: 複数の処理経路による競合を解消
    // joystick actionのみをサポート、他の経路は削除
    if (strcmp(action, "joystick") == 0) {
        if (!motorController_.isCalibrated()) {
            responseDoc["status"] = "Error: ESCs not calibrated. Please press Start.";
            responseDoc["error"] = true;
            responseDoc["calibrated"] = false;
            responseDoc["device_busy"] = false;
            httpStatusCode = 400;
            Serial.printf("[WEB] Control command received before ESC calibration from %s.\n", clientIP.c_str());
            motorController_.stopMotors();
        } else {
            if (doc.containsKey("x") && doc.containsKey("y")) {
                // Input validation with bounds checking
                float joystick_x = doc["x"].as<float>();
                float joystick_y = doc["y"].as<float>();
                float joystick_radius = doc.containsKey("max_d") ? doc["max_d"].as<float>() : DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
                
                // Validate input ranges to prevent overflow/underflow
                if (abs(joystick_x) > joystick_radius * 2 || abs(joystick_y) > joystick_radius * 2) {
                    responseDoc["status"] = "Error: Joystick coordinates out of bounds.";
                    responseDoc["error"] = true;
                    responseDoc["calibrated"] = motorController_.isCalibrated();
                    responseDoc["motors_enabled"] = false;
                    responseDoc["device_busy"] = false;
                    httpStatusCode = 400;
                    Serial.printf("[WEB] Joystick coordinates out of bounds from %s: x=%.2f, y=%.2f, radius=%.2f\n", clientIP.c_str(), joystick_x, joystick_y, joystick_radius);
                    return; // Early return to avoid further processing
                }
                
                // Additional safety: ensure joystick_radius is reasonable
                if (joystick_radius < 10 || joystick_radius > 500) {
                    joystick_radius = DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
                    Serial.printf("[WEB] Invalid joystick_radius value from %s, using default: %.2f\n", clientIP.c_str(), joystick_radius);
                }
                  Serial.printf("[WEB] ★UNIFIED PATH★ Received joystick command from %s: x=%.2f, y=%.2f, radius=%.2f\n", clientIP.c_str(), joystick_x, joystick_y, joystick_radius);
                
                // ★重要: drive()を呼び出す前の状態確認
                bool motorEnabledBefore = motorController_.canRunMotors();
                
                motorController_.drive(joystick_x, joystick_y, joystick_radius);
                
                // ★重要: drive()呼び出し後の状態確認（自動有効化されたか確認）
                bool motorEnabledAfter = motorController_.canRunMotors();
                
                if (!motorEnabledBefore && motorEnabledAfter) {
                    Serial.printf("[WEB] ★AUTO-ENABLE DETECTED★ Motors auto-enabled by drive() from %s\n", clientIP.c_str());
                }
                
                responseDoc["status"] = "Joystick input received (UNIFIED PATH).";
                responseDoc["calibrated"] = motorController_.isCalibrated();
                responseDoc["motors_enabled"] = motorController_.canRunMotors(); // 実際の状態を反映
                responseDoc["device_busy"] = false;
                responseDoc["controller_ip"] = clientIP;
                
                // ★修正: ジョイスティック操作時のデバッグ情報を抑制（ちらつき軽減）
                // Add debug information to response
                // responseDoc["debug"]["received_x"] = joystick_x;
                // responseDoc["debug"]["received_y"] = joystick_y;
                // responseDoc["debug"]["max_displacement"] = joystick_radius;
                // responseDoc["debug"]["normalized_x"] = joystick_x / joystick_radius;
                // responseDoc["debug"]["normalized_y"] = joystick_y / joystick_radius;
                // responseDoc["debug"]["timestamp"] = millis();
            } else {
                responseDoc["status"] = "Error: Missing x/y for joystick control.";
                responseDoc["error"] = true;
                responseDoc["calibrated"] = motorController_.isCalibrated();
                responseDoc["motors_enabled"] = false;
                responseDoc["device_busy"] = false;
                httpStatusCode = 400;
                Serial.printf("[WEB] Control command missing x/y data from %s.\n", clientIP.c_str());
                motorController_.stopMotors();
            }
        }
    } else if (strcmp(action, "start") == 0) {
        // ★修正: Start時の制御権管理を簡素化と確実な状態復帰
        // 制御権を確実に取得または維持
        currentControllerIP_ = clientIP;
        isControllerActive_ = true;
        lastActivityTime_ = millis();
        Serial.printf("[WEB] ★START★ Control acquired/maintained by %s for start operation\n", clientIP.c_str());
        
        if (!motorController_.isCalibrated()) {
            // 未キャリブレーション状態：フルキャリブレーション実行
            Serial.printf("[WEB] ★START★ Received start command from %s, initiating pulse signals and ESC calibration.\n", clientIP.c_str());
            motorController_.startPulseSignals();
            motorController_.calibrateESCs();
            motorController_.setCanRunMotors(true);
            responseDoc["status"] = "ESCs calibrated. Motors enabled.";
            responseDoc["calibrated"] = true;
            responseDoc["motors_enabled"] = true;
            responseDoc["device_busy"] = false;
            responseDoc["controller_ip"] = clientIP;
            responseDoc["stop_state"] = false; // ★追加: Stop状態フラグをクリア
            Serial.printf("[WEB] ★START★ ESCs calibrated. Motors enabled for %s.\n", clientIP.c_str());
        } else {
            // キャリブレーション済み状態：モーター再有効化のみ
            Serial.printf("[WEB] ★START★ Received start command from %s, re-enabling motors (ESCs already calibrated).\n", clientIP.c_str());
            motorController_.startPulseSignals(); // パルス信号が停止していた場合に備えて
            motorController_.setCanRunMotors(true); // 確実にモーター駆動を有効化
            
            // ★追加: 状態の確認とデバッグ出力
            Serial.printf("[WEB] ★START★ After setCanRunMotors: calibrated=%s, can_run=%s\n", 
                         motorController_.isCalibrated() ? "true" : "false",
                         motorController_.canRunMotors() ? "true" : "false");
            
            responseDoc["status"] = "Motors re-enabled. Ready for operation."; // ★修正: より明確なメッセージ
            responseDoc["calibrated"] = true;
            responseDoc["motors_enabled"] = true; // ★修正: Start後は確実にtrueに設定
            responseDoc["device_busy"] = false;
            responseDoc["controller_ip"] = clientIP;
            responseDoc["stop_state"] = false; // ★追加: Stop状態フラグをクリア
            Serial.printf("[WEB] ★START★ Motors successfully re-enabled for %s.\n", clientIP.c_str());
        }
    } else if (strcmp(action, "stop") == 0) {
        Serial.printf("[WEB] ★STOP★ Received stop command from %s.\n", clientIP.c_str());
        motorController_.stopMotors();
        // ★修正: 停止時は制御権を解放しない（同一デバイスが再開できるよう維持）
        // releaseController(); // コメントアウト
        
        // ★追加: 停止後の状態確認
        Serial.printf("[WEB] ★STOP★ After stopMotors: calibrated=%s, can_run=%s\n", 
                     motorController_.isCalibrated() ? "true" : "false",
                     motorController_.canRunMotors() ? "true" : "false");
        
        // ★追加: Stop状態の確実な通知
        responseDoc["status"] = "Motors stopped. Press START to re-enable.";
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = false; // ★修正: Stop後は確実にfalseに設定
        responseDoc["device_busy"] = false;
        responseDoc["controller_ip"] = clientIP; // ★追加: 制御権を維持
        responseDoc["stop_state"] = true; // ★追加: 明確なStop状態フラグ
        Serial.printf("[WEB] ★STOP★ Motors stopped by command from %s. START required for restart.\n", clientIP.c_str());    } else if (strcmp(action, "ping") == 0) {
        // ★修正: Pingレスポンス - ステータス表示を上書きしないよう改善
        // Simple ping response for connection testing
        responseDoc["status"] = "ping_ok"; // ★変更: 汎用ステータスではなく特殊なping応答
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = motorController_.canRunMotors();
        responseDoc["device_busy"] = (isControllerActive_ && !isCurrentController(clientIP));
        responseDoc["controller_ip"] = currentControllerIP_;
        responseDoc["is_controller"] = isCurrentController(clientIP);
        responseDoc["ping_response"] = true; // ★追加: ping応答フラグ
        Serial.printf("[WEB] Ping request received from %s\n", clientIP.c_str());
    } else {
        responseDoc["status"] = "Unknown action: " + String(action);
        responseDoc["error"] = true;
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = motorController_.canRunMotors();
        responseDoc["device_busy"] = false;
        httpStatusCode = 400;
        Serial.printf("[WEB] Unknown action from %s: %s\n", clientIP.c_str(), action);
    }    // 応答を送信
    serializeJson(responseDoc, responseMessage);
    server_.send(httpStatusCode, "application/json; charset=utf-8", responseMessage);
    
    // ★修正: ジョイスティック操作時のレスポンスログを抑制（ちらつき軽減）
    if (strcmp(action, "joystick") != 0) {
        Serial.printf("[WEB] Response sent to %s: status=%d with UTF-8 encoding\n", clientIP.c_str(), httpStatusCode);
    }
}

void WebServerManager::enableDebugMode(bool enable) {
    webContentManager_.enableDebugMode(enable);
    if (enable) {
        Serial.println("[WEB] Debug mode enabled");
    } else {
        Serial.println("[WEB] Debug mode disabled");
    }
}

void WebServerManager::handleLogError() {
    if (server_.method() != HTTP_POST) {
        server_.send(405, "text/plain; charset=utf-8", "Method Not Allowed");
        return;
    }

    String requestBody = server_.arg("plain");
    if (requestBody.length() == 0) {
        server_.send(400, "text/plain; charset=utf-8", "Bad Request: Empty body");
        return;
    }

    // Parse JSON error data
    StaticJsonDocument<512> doc;
    DeserializationError error = deserializeJson(doc, requestBody);
      if (error) {
        Serial.printf("[WEB] Failed to parse error log JSON: %s\n", error.c_str());
        server_.send(400, "text/plain; charset=utf-8", "Bad Request: Invalid JSON");
        return;
    }

    // Extract error information
    String level = doc["level"] | "error";
    String message = doc["message"] | "Unknown error";
    String filename = doc["filename"] | "unknown";
    int line = doc["line"] | 0;
    int column = doc["column"] | 0;
    String userAgent = doc["userAgent"] | "unknown";
    String url = doc["url"] | "unknown";
    String timestamp = doc["timestamp"] | "unknown";    // Log the error with proper formatting
    Serial.printf("[WEB] [JavaScript %s] %s\n", level.c_str(), message.c_str());
    Serial.printf("  File: %s:%d:%d\n", filename.c_str(), line, column);
    Serial.printf("  URL: %s\n", url.c_str());
    Serial.printf("  User-Agent: %s\n", userAgent.c_str());
    Serial.printf("  Timestamp: %s\n", timestamp.c_str());

    server_.send(200, "text/plain; charset=utf-8", "Error logged successfully");
}

// ★追加: 複数デバイス制御のためのメソッド実装

bool WebServerManager::isCurrentController(const String& clientIP) {
    return isControllerActive_ && (currentControllerIP_ == clientIP);
}

bool WebServerManager::canBecomeController(const String& clientIP) {
    unsigned long currentTime = millis();
    
    // タイムアウトチェック
    if (isControllerActive_ && (currentTime - lastActivityTime_ > CONTROLLER_TIMEOUT_MS)) {
        Serial.printf("[WEB] Controller timeout detected. Releasing: %s\n", currentControllerIP_.c_str());
        releaseController();
    }
    
    // 制御中でない、または現在のコントローラーと同じIPの場合は制御可能
    return !isControllerActive_ || (currentControllerIP_ == clientIP);
}

void WebServerManager::setCurrentController(const String& clientIP) {
    // ★追加: 制御権変更時の自動STOP処理
    if (isControllerActive_ && currentControllerIP_ != clientIP && motorController_.canRunMotors()) {
        // 制御権が他のデバイスに移る場合、前の制御デバイスのために自動STOP
        Serial.printf("[WEB] Controller changing from %s to %s - sending auto STOP\n", 
                     currentControllerIP_.c_str(), clientIP.c_str());
        sendAutoStopCommand();
    }
    
    if (!isControllerActive_ || currentControllerIP_ != clientIP) {
        currentControllerIP_ = clientIP;
        isControllerActive_ = true;
        Serial.printf("[WEB] Controller set to: %s\n", clientIP.c_str());
    }
    lastActivityTime_ = millis(); // アクティビティ時刻を更新
}

void WebServerManager::releaseController() {
    if (isControllerActive_) {
        Serial.printf("[WEB] Controller released: %s\n", currentControllerIP_.c_str());
        currentControllerIP_ = "";
        isControllerActive_ = false;
        lastActivityTime_ = 0;
    }
}

void WebServerManager::handleDeviceBusy() {
    StaticJsonDocument<128> busyResponse;
    busyResponse["status"] = "現在他デバイスが使用中。操作できません。";
    busyResponse["error"] = true;
    busyResponse["device_busy"] = true;
    busyResponse["current_controller"] = currentControllerIP_;
    busyResponse["calibrated"] = motorController_.isCalibrated();
    busyResponse["motors_enabled"] = false;
    
    String responseString;
    serializeJson(busyResponse, responseString);
    server_.send(423, "application/json; charset=utf-8", responseString); // 423 Locked
}

// ★追加: 接続監視とSTOP自動送信のためのメソッド実装

void WebServerManager::checkConnectionAndAutoStop() {
    unsigned long currentTime = millis();      // ★修正: 10秒間隔でチェック（ちらつき軽減）
    if (currentTime - lastConnectionCheck_ < CONNECTION_CHECK_INTERVAL) {
        return;
    }
    lastConnectionCheck_ = currentTime;
    
    // 制御中でモーターが動作している場合のみチェック
    if (!isControllerActive_ || !motorController_.canRunMotors()) {
        return;
    }
    
    // タイムアウトチェック（3分間アクティビティなし）
    if (currentTime - lastActivityTime_ > CONTROLLER_TIMEOUT_MS) {
        Serial.printf("[WEB] Controller timeout detected: %s (%.1f minutes)\n", 
                     currentControllerIP_.c_str(), 
                     (float)(currentTime - lastActivityTime_) / 60000.0);
        
        // タイムアウト時は自動STOP送信
        sendAutoStopCommand();
        releaseController();
        return;
    }
    
    // 接続クライアント数をチェック（Wi-Fi APとして動作している場合）
    int connectedClients = WiFi.softAPgetStationNum();
    
    // 制御中のデバイスが切断された可能性をチェック
    if (connectedClients == 0 && isControllerActive_) {
        Serial.printf("[WEB] All clients disconnected - sending auto STOP for safety\n");
        sendAutoStopCommand();
        releaseController();
    } else if (connectedClients > 0) {
        // クライアントが接続されているが、制御中デバイスの接続状態は直接確認できないため
        // アクティビティベースの判断のみ使用
        Serial.printf("[WEB] %d client(s) connected, controller: %s, last activity: %.1fs ago\n",
                     connectedClients, currentControllerIP_.c_str(),
                     (float)(currentTime - lastActivityTime_) / 1000.0);
    }
}

void WebServerManager::sendAutoStopCommand() {
    if (!motorController_.canRunMotors()) {
        return; // 既に停止している場合は何もしない
    }
    
    Serial.println("[WEB] ★AUTO STOP★ Sending automatic stop command for safety");
    
    // モーターを停止
    motorController_.stopMotors();
    
    // 制御権も解放（ここで呼ぶか、呼び出し元で呼ぶかは状況による）
    // releaseController(); // 呼び出し元で処理する
    
    Serial.println("[WEB] Auto stop command executed successfully");
}

bool WebServerManager::isClientConnected(const String& clientIP) {
    // ESP32/Pico WのWi-Fi APモードでは、個別クライアントの接続状態を
    // 直接確認する標準的な方法が限られているため、
    // アクティビティベースの判断を主に使用
    
    // 代替手段として、最後のアクティビティ時刻から判断
    unsigned long currentTime = millis();
    unsigned long timeSinceActivity = currentTime - lastActivityTime_;
    
    // 30秒以内にアクティビティがあれば接続中と判断
    return (timeSinceActivity < 30000);
}
