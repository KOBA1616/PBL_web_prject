#include "WebServerManager.h"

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
    if (!LittleFS.exists("/index.html")) {
        logger_.error("WebServerManager FS Error: /index.html not found!");
        server_.send(404, "text/plain", "File Not Found: /index.html. Please upload filesystem image.");
        return;
    }
    File file = LittleFS.open("/index.html", "r");
    if (!file) {
        logger_.error("WebServerManager FS Error: Failed to open /index.html for reading.");
        server_.send(500, "text/plain", "Server Error: Could not open HTML file.");
        return;
    }
    server_.streamFile(file, "text/html");
    file.close();
    logger_.infof("WebServerManager: Served /index.html (Size: %d bytes) from LittleFS", file.size());
}

void WebServerManager::handleControl() {
    if (server_.method() != HTTP_POST) {
        logger_.warn("WebServerManager: Received non-POST request on /control. Stopping motors.");
        motorController_.stopMotors(); // 安全のため停止
        server_.send(405, "text/plain", "Method Not Allowed");
        return;
    }

    String action = server_.arg("action"); // "action" をまず取得試行

    if (action != "") { // "action" パラメータが存在する場合
        logger_.infof("WebServerManager Action: %s", action.c_str());

        if (action == "start") {
            logger_.info("WebServerManager Command: Start");
            if (!motorController_.isCalibrated()) {
                logger_.info("WebServerManager: ESCs not calibrated. Calibrating now...");
                motorController_.calibrateESCs();
            } else {
                logger_.info("WebServerManager: ESCs already calibrated. Ensuring motors are stopped.");
            }
            motorController_.stopMotors(); // キャリブレーション後または既にキャリブレーション済みの場合、モーターを停止状態にする
            server_.send(200, "text/plain", "Start command processed. Motors are in neutral.");
        } else if (action == "stop") {
            logger_.info("WebServerManager Command: Stop");
            motorController_.stopMotors();
            server_.send(200, "text/plain", "Stop command processed. Motors stopped.");
        } else {
            logger_.warnf("WebServerManager: Unknown action '%s' received. Stopping motors.", action.c_str());
            motorController_.stopMotors(); // 未知のアクションの場合は安全のため停止
            server_.send(400, "text/plain", "Unknown action.");
        }
    } else if (server_.hasArg("x") && server_.hasArg("y") && server_.hasArg("angle")) { // ジョイスティック操作の場合
        if (!motorController_.isCalibrated()) {
            logger_.warn("WebServerManager: Joystick command received, but ESCs are not calibrated. Stopping motors and ignoring.");
            motorController_.stopMotors(); // 安全のため停止
            server_.send(403, "text/plain", "ESCs not calibrated. Send 'start' action first.");
            return;
        }
        String x_str = server_.arg("x");
        String y_str = server_.arg("y");
        // String angle_str = server_.arg("angle"); // Angle not currently used

        logger_.debugf("WebServerManager Joystick: X: %s, Y: %s", x_str.c_str(), y_str.c_str());

        float x_val = x_str.toFloat();
        float y_val = y_str.toFloat();

        // TODO: x_val, y_val の妥当性チェック (例: NaNでないか、極端な値でないか) を追加することも検討
        // if (isnan(x_val) || isnan(y_val)) {
        //     logger_.error("WebServerManager: Invalid joystick float values. Stopping motors.");
        //     motorController_.stopMotors();
        //     server_.send(400, "text/plain", "Invalid joystick data.");
        //     return;
        // }

        const float MAX_JOYSTICK_DISPLACEMENT = 82.5; 
        motorController_.drive(x_val, y_val, MAX_JOYSTICK_DISPLACEMENT);
        server_.send(200, "text/plain", "Joystick command processed.");

    } else {
        logger_.warn("WebServerManager: No valid command parameters received (action or x,y,angle). Stopping motors.");
        motorController_.stopMotors(); // 有効なパラメータがない場合は安全のため停止
        server_.send(400, "text/plain", "Invalid command parameters.");
    }
}
