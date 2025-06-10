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
    if (server_.method() != HTTP_POST) {
        server_.send(405, "text/plain", "Method Not Allowed");
        logger_.warn("[Network] /control - Method Not Allowed");
        return;
    }

    String body = server_.arg("plain");
    StaticJsonDocument<256> doc;
    DeserializationError error = deserializeJson(doc, body);

    if (error) {
        StaticJsonDocument<128> errorResponseDoc;
        errorResponseDoc["status"] = "Invalid JSON";
        errorResponseDoc["error"] = true;
        errorResponseDoc["calibrated"] = motorController_.isCalibrated();
        String errorResponseString;
        serializeJson(errorResponseDoc, errorResponseString);
        server_.send(400, "application/json", errorResponseString);
        logger_.warnf("[Network] /control - Invalid JSON received: %s", error.c_str());
        motorController_.stopMotors();
        return;
    }

    const char* action = doc["action"];
    String responseMessage;
    int httpStatusCode = 200;
    StaticJsonDocument<128> responseDoc;

    if (action == nullptr) {
        responseDoc["status"] = "Unknown action";
        responseDoc["error"] = true;
        responseDoc["calibrated"] = motorController_.isCalibrated();
        serializeJson(responseDoc, responseMessage);
        server_.send(400, "application/json", responseMessage);
        logger_.warn("[Network] /control - Unknown action (null)");
        motorController_.stopMotors();
        return;
    }

    logger_.infof("[Network] /control - Action: %s", action);
    
    if (strcmp(action, "start") == 0) {
        if (!motorController_.isCalibrated()) {
            logger_.info("WebServer: Received start command, initiating pulse signals and ESC calibration.");
            motorController_.startPulseSignals();
            motorController_.calibrateESCs();
            motorController_.setCanRunMotors(true);
            responseDoc["status"] = "ESCs calibrated. Motors enabled.";
            responseDoc["calibrated"] = true;
            responseDoc["motors_enabled"] = true;
            logger_.info("WebServer: ESCs calibrated. Motors enabled.");
        } else {
            motorController_.startPulseSignals();
            motorController_.setCanRunMotors(true);
            responseDoc["status"] = "ESCs already calibrated. Motors re-enabled.";
            responseDoc["calibrated"] = true;
            responseDoc["motors_enabled"] = true;
            logger_.info("WebServer: Received start command, but ESCs already calibrated. Motors re-enabled.");
        }
    } else if (strcmp(action, "stop") == 0) {
        logger_.info("WebServer: Received stop command.");
        motorController_.stopMotors();
        responseDoc["status"] = "Motors stopped. Press Start to re-enable.";
        responseDoc["calibrated"] = motorController_.isCalibrated();        responseDoc["motors_enabled"] = false;
        logger_.info("WebServer: Motors stopped by command. UI disabled until restart.");
    } else if (strcmp(action, "ping") == 0) {
        // Simple ping response for connection testing
        responseDoc["status"] = "Server online";
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = motorController_.canRunMotors();
        logger_.debug("WebServer: Ping request received");
    } else if (strcmp(action, "joystick") == 0) {
        if (!motorController_.isCalibrated()) {
            responseDoc["status"] = "Error: ESCs not calibrated. Please press Start.";
            responseDoc["error"] = true;
            responseDoc["calibrated"] = false;
            httpStatusCode = 400;
            logger_.warn("WebServer: Control command received before ESC calibration.");
            motorController_.stopMotors();        } else {
            if (doc.containsKey("x") && doc.containsKey("y")) {
                // Input validation with bounds checking
                float x = doc["x"].as<float>();
                float y = doc["y"].as<float>();
                float max_d = doc.containsKey("max_d") ? doc["max_d"].as<float>() : DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
                
                // Validate input ranges to prevent overflow/underflow
                if (abs(x) > max_d * 2 || abs(y) > max_d * 2) {
                    responseDoc["status"] = "Error: Joystick coordinates out of bounds.";
                    responseDoc["error"] = true;
                    responseDoc["calibrated"] = motorController_.isCalibrated();
                    responseDoc["motors_enabled"] = false;
                    httpStatusCode = 400;
                    logger_.warnf("WebServer: Joystick coordinates out of bounds: x=%.2f, y=%.2f, max_d=%.2f", x, y, max_d);
                    return; // Early return to avoid further processing
                }
                
                // Additional safety: ensure max_d is reasonable
                if (max_d < 10 || max_d > 500) {
                    max_d = DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
                    logger_.warnf("WebServer: Invalid max_d value, using default: %.2f", max_d);
                }
                
                logger_.debugf("WebServer: Received joystick command: x=%.2f, y=%.2f, max_d=%.2f", x, y, max_d);
                motorController_.drive(x, y, max_d);
                responseDoc["status"] = "Joystick input received.";
                responseDoc["calibrated"] = true;
                responseDoc["motors_enabled"] = true;
            } else {
                responseDoc["status"] = "Error: Missing x/y for joystick control.";
                responseDoc["error"] = true;
                responseDoc["calibrated"] = motorController_.isCalibrated();
                responseDoc["motors_enabled"] = false;
                httpStatusCode = 400;
                logger_.warn("WebServer: Control command missing x/y data.");
                motorController_.stopMotors();
            }
        }
    } else {
        responseDoc["status"] = "Unknown action: " + String(action);
        responseDoc["error"] = true;
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = false;
        httpStatusCode = 400;
        logger_.warnf("WebServer: Received unknown action: %s", action);
        motorController_.stopMotors();
    }

    responseMessage = "";
    serializeJson(responseDoc, responseMessage);
    
    if (responseMessage.length() == 0) {
        responseMessage = "{\"status\":\"Error: Empty response\",\"error\":true,\"calibrated\":false}";
        httpStatusCode = 500;
        logger_.error("WebServer: Generated empty response, sending error instead");
    }
    
    server_.send(httpStatusCode, "application/json", responseMessage);
}
