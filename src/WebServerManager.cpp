#include "WebServerManager.h"
#include <ArduinoJson.h> // ArduinoJsonライブラリをインクルード
#include "html_content.h" // ★ 追加: PROGMEMに格納されたHTMLの宣言をインクルード

WebServerManager::WebServerManager(MotorController& motorController, Logger& logger)
    : server_(80), motorController_(motorController), logger_(logger) {
}

void WebServerManager::begin() {
    setupRoutes();
    server_.begin();
    logger_.info("WebServerManager: HTTP server started.");
}

void WebServerManager::handleClient() {
    server_.handleClient();
}

void WebServerManager::setupRoutes() {
    server_.on("/", HTTP_GET, [this]() { this->handleRoot(); });
    server_.on("/control", HTTP_POST, [this]() { this->handleControl(); });
    // Add other routes here if needed
}

void WebServerManager::handleRoot() {
    // LittleFS.exists や LittleFS.open を使用していた部分を削除
    server_.send_P(200, "text/html", index_html); // ★ 変更: PROGMEMからHTMLを送信
    logger_.infof("WebServerManager: Served /index.html from PROGMEM");
}

void WebServerManager::handleControl() {
    if (server_.method() != HTTP_POST) { // Changed server-> to server_.
        server_.send(405, "text/plain", "Method Not Allowed"); // Changed server-> to server_.
        logger_.warn("[Network] /control - Method Not Allowed");
        return;
    }

    String body = server_.arg("plain"); // Changed server-> to server_.
    StaticJsonDocument<256> doc; // Adjust size as needed
    DeserializationError error = deserializeJson(doc, body);

    if (error) {
        StaticJsonDocument<128> errorResponseDoc;
        errorResponseDoc["status"] = "Invalid JSON";
        errorResponseDoc["error"] = true;
        String errorResponseString;
        serializeJson(errorResponseDoc, errorResponseString);
        server_.send(400, "application/json", errorResponseString); // Changed server-> to server_.
        logger_.warnf("[Network] /control - Invalid JSON received: %s", error.c_str());
        motorController_.stopMotors();
        return;
    }

    const char* action = doc["action"];
    String responseMessage;
    int httpStatusCode = 200;
    StaticJsonDocument<128> responseDoc; // For crafting JSON responses

    if (action == nullptr) {
        responseDoc["status"] = "Unknown action";
        responseDoc["error"] = true;
        serializeJson(responseDoc, responseMessage);
        server_.send(400, "application/json", responseMessage); // Changed server-> to server_.
        logger_.warn("[Network] /control - Unknown action (null)");
        motorController_.stopMotors();
        return;
    }

    logger_.infof("[Network] /control - Action: %s", action);    if (strcmp(action, "start") == 0) {
        if (!motorController_.isCalibrated()) {
            logger_.info("WebServer: Received start command, initiating pulse signals and ESC calibration.");
            motorController_.startPulseSignals(); // ★ 追加: パルス信号開始
            motorController_.calibrateESCs(); // This will set motors to neutral after calibration
            motorController_.setCanRunMotors(true); // Enable motor driving after calibration
            responseDoc["status"] = "ESCs calibrated. Motors enabled.";
            responseDoc["calibrated"] = true;
            responseDoc["motors_enabled"] = true;
            logger_.info("WebServer: ESCs calibrated. Motors enabled.");
        } else {
            motorController_.startPulseSignals(); // ★ 追加: パルス信号開始（既にキャリブレーション済みの場合）
            motorController_.setCanRunMotors(true); // Re-enable motor driving if already calibrated
            responseDoc["status"] = "ESCs already calibrated. Motors re-enabled.";
            responseDoc["calibrated"] = true;
            responseDoc["motors_enabled"] = true;
            logger_.info("WebServer: Received start command, but ESCs already calibrated. Motors re-enabled.");
        }} else if (strcmp(action, "stop") == 0) {
        logger_.info("WebServer: Received stop command.");
        motorController_.stopMotors(); // Corrected method name
        responseDoc["status"] = "Motors stopped. Press Start to re-enable.";
        responseDoc["calibrated"] = motorController_.isCalibrated(); // Keep calibrated state
        responseDoc["motors_enabled"] = false; // Motors disabled until restart
        logger_.info("WebServer: Motors stopped by command. UI disabled until restart."); // Changed from logMotorStateChange
    } else if (strcmp(action, "joystick") == 0) { // Changed "control" to "joystick"
        if (!motorController_.isCalibrated()) {
            responseDoc["status"] = "Error: ESCs not calibrated. Please press Start.";
            responseDoc["error"] = true;
            responseDoc["calibrated"] = false;
            httpStatusCode = 400; // Bad Request
            logger_.warn("WebServer: Control command received before ESC calibration.");
            motorController_.stopMotors(); // Corrected method name & ensure motors are stopped        } else {
            if (doc.containsKey("x") && doc.containsKey("y")) {
                int x = doc["x"];
                int y = doc["y"];
                float max_d = doc.containsKey("max_d") ? doc["max_d"].as<float>() : DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
                logger_.debugf("WebServer: Received joystick command: x=%d, y=%d, max_d=%.2f", x, y, max_d);
                motorController_.drive(x, y, max_d);
                responseDoc["status"] = "Joystick input received.";
                responseDoc["calibrated"] = true;
                responseDoc["motors_enabled"] = true;
                // logger_.info("WebServer: Motors potentially active via control."); // Changed from logMotorStateChange            } else {
                responseDoc["status"] = "Error: Missing x/y for joystick control.";
                responseDoc["error"] = true;
                responseDoc["calibrated"] = motorController_.isCalibrated();
                responseDoc["motors_enabled"] = false;
                httpStatusCode = 400;
                logger_.warn("WebServer: Control command missing x/y data.");
                motorController_.stopMotors(); // Corrected method name
            }
        }    } else {
        responseDoc["status"] = "Unknown action: " + String(action);
        responseDoc["error"] = true;
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = false;
        httpStatusCode = 400;
        logger_.warnf("WebServer: Received unknown action: %s", action);
        motorController_.stopMotors(); // Corrected method name & stop motors on unknown action
    }

    responseMessage = ""; // Clear before serializing new response
    serializeJson(responseDoc, responseMessage);
    server_.send(httpStatusCode, "application/json", responseMessage); // Changed server-> to server_.
}
