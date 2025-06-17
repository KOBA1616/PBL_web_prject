#include "WebServerManager.h"
#include <ArduinoJson.h> // ArduinoJsonライブラリをインクルード

WebServerManager::WebServerManager(MotorController& motorController, MotionProcessor& motionProcessor)
    : server_(80), motorController_(motorController), motionProcessor_(motionProcessor) {
}

void WebServerManager::begin() {
    setupRoutes();
    server_.begin();
    Serial.println("[WEB] HTTP server started.");
}

void WebServerManager::handleClient() {
    server_.handleClient();
}

void WebServerManager::setupRoutes() {
    server_.on("/", HTTP_GET, [this]() { this->handleRoot(); });
    server_.on("/control", HTTP_POST, [this]() { this->handleControl(); });
    server_.on("/log", HTTP_POST, [this]() { this->handleLogError(); });
    // Add other routes here if needed
}

void WebServerManager::handleRoot() {
    String html = webContentManager_.getCompleteHTML();
    server_.send(200, "text/html", html);
    Serial.printf("[WEB] Served complete HTML (%d bytes)\n", html.length());
}

void WebServerManager::handleControl() {
    if (server_.method() != HTTP_POST) {
        server_.send(405, "text/plain", "Method Not Allowed");
        Serial.println("[WEB] /control - Method Not Allowed");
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
        Serial.printf("[WEB] /control - Invalid JSON received: %s\n", error.c_str());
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
        Serial.println("[WEB] /control - Unknown action (null)");
        motorController_.stopMotors();
        return;
    }    Serial.printf("[WEB] /control - Action: %s\n", action);
      // Check for new data formats first (x,y coordinates or direct commands)
    if (doc.containsKey("x") && doc.containsKey("y") && !doc.containsKey("action")) {
        // New format: direct x,y coordinates (center 0,0)
        int joystick_x = doc["x"].as<int>();
        int joystick_y = doc["y"].as<int>();
        
        Serial.printf("[WEB] ★OLD PATH★ Received joystick coordinates: x=%d, y=%d\n", joystick_x, joystick_y);
        
        // Process through MotionProcessor
        motionProcessor_.processJoystickData(joystick_x, joystick_y);
        
        responseDoc["status"] = "Joystick coordinates processed (OLD PATH).";
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = motorController_.canRunMotors();
        responseDoc["received_x"] = joystick_x;
        responseDoc["received_y"] = joystick_y;
    } else if (doc.containsKey("command") && !doc.containsKey("action")) {
        // New format: direct command
        String command = doc["command"].as<String>();
        Serial.printf("[WEB] Received direct command: %s\n", command.c_str());
        
        // Process through MotionProcessor
        motionProcessor_.processCommand(command);
        
        if (command == "start") {
            if (!motorController_.isCalibrated()) {
                motorController_.startPulseSignals();
                motorController_.calibrateESCs();
                motorController_.setCanRunMotors(true);
                responseDoc["status"] = "Start command processed. ESCs calibrated.";
                responseDoc["calibrated"] = true;
                responseDoc["motors_enabled"] = true;
            } else {
                motorController_.startPulseSignals();
                motorController_.setCanRunMotors(true);
                responseDoc["status"] = "Start command processed. Motors re-enabled.";
                responseDoc["calibrated"] = true;
                responseDoc["motors_enabled"] = true;
            }
        } else if (command == "stop") {
            motorController_.stopMotors();
            responseDoc["status"] = "Stop command processed. Motors stopped.";
            responseDoc["calibrated"] = motorController_.isCalibrated();
            responseDoc["motors_enabled"] = false;
        } else {
            responseDoc["status"] = "Unknown command: " + command;
            responseDoc["error"] = true;
            responseDoc["calibrated"] = motorController_.isCalibrated();
            responseDoc["motors_enabled"] = motorController_.canRunMotors();
            httpStatusCode = 400;
        }
    } else if (strcmp(action, "start") == 0) {
        if (!motorController_.isCalibrated()) {
            Serial.println("[WEB] Received start command, initiating pulse signals and ESC calibration.");
            motorController_.startPulseSignals();
            motorController_.calibrateESCs();
            motorController_.setCanRunMotors(true);
            responseDoc["status"] = "ESCs calibrated. Motors enabled.";
            responseDoc["calibrated"] = true;
            responseDoc["motors_enabled"] = true;
            Serial.println("[WEB] ESCs calibrated. Motors enabled.");
        } else {
            motorController_.startPulseSignals();
            motorController_.setCanRunMotors(true);
            responseDoc["status"] = "ESCs already calibrated. Motors re-enabled.";
            responseDoc["calibrated"] = true;
            responseDoc["motors_enabled"] = true;
            Serial.println("[WEB] Received start command, but ESCs already calibrated. Motors re-enabled.");
        }    } else if (strcmp(action, "stop") == 0) {
        Serial.println("[WEB] Received stop command.");
        motorController_.stopMotors();
        responseDoc["status"] = "Motors stopped. Press Start to re-enable.";
        responseDoc["calibrated"] = motorController_.isCalibrated();        responseDoc["motors_enabled"] = false;
        Serial.println("[WEB] Motors stopped by command. UI disabled until restart.");    } else if (strcmp(action, "ping") == 0) {
        // Simple ping response for connection testing        responseDoc["status"] = "Server online";
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = motorController_.canRunMotors();
        Serial.println("[WEB] Ping request received");
    } else if (strcmp(action, "joystick") == 0) {
        if (!motorController_.isCalibrated()) {
            responseDoc["status"] = "Error: ESCs not calibrated. Please press Start.";
            responseDoc["error"] = true;
            responseDoc["calibrated"] = false;
            httpStatusCode = 400;
            Serial.println("[WEB] Control command received before ESC calibration.");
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
                    httpStatusCode = 400;
                    Serial.printf("[WEB] Joystick coordinates out of bounds: x=%.2f, y=%.2f, radius=%.2f\n", joystick_x, joystick_y, joystick_radius);                    return; // Early return to avoid further processing
                }
                
                // Additional safety: ensure joystick_radius is reasonable
                if (joystick_radius < 10 || joystick_radius > 500) {
                    joystick_radius = DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
                    Serial.printf("[WEB] Invalid joystick_radius value, using default: %.2f\n", joystick_radius);
                }
                  Serial.printf("[WEB] ★NEW PATH★ Received joystick command: x=%.2f, y=%.2f, radius=%.2f\n", joystick_x, joystick_y, joystick_radius);
                motorController_.drive(joystick_x, joystick_y, joystick_radius);
                responseDoc["status"] = "Joystick input received (NEW PATH).";responseDoc["calibrated"] = true;
                responseDoc["motors_enabled"] = true;
                
                // Add debug information to response
                responseDoc["debug"]["received_x"] = joystick_x;
                responseDoc["debug"]["received_y"] = joystick_y;
                responseDoc["debug"]["max_displacement"] = joystick_radius;
                responseDoc["debug"]["normalized_x"] = joystick_x / joystick_radius;
                responseDoc["debug"]["normalized_y"] = joystick_y / joystick_radius;
                responseDoc["debug"]["timestamp"] = millis();
            } else {
                responseDoc["status"] = "Error: Missing x/y for joystick control.";
                responseDoc["error"] = true;
                responseDoc["calibrated"] = motorController_.isCalibrated();
                responseDoc["motors_enabled"] = false;
                httpStatusCode = 400;                Serial.println("[WEB] Control command missing x/y data.");
                motorController_.stopMotors();
            }
        }
    } else {
        responseDoc["status"] = "Unknown action: " + String(action);
        responseDoc["error"] = true;
        responseDoc["calibrated"] = motorController_.isCalibrated();
        responseDoc["motors_enabled"] = false;
        httpStatusCode = 400;
        Serial.printf("[WEB] Received unknown action: %s\n", action);
        motorController_.stopMotors();
    }    responseMessage = "";
    serializeJson(responseDoc, responseMessage);
    
    if (responseMessage.length() == 0) {
        responseMessage = "{\"status\":\"Error: Empty response\",\"error\":true,\"calibrated\":false}";
        httpStatusCode = 500;
        Serial.println("[WEB] Generated empty response, sending error instead");
    }
    
    server_.send(httpStatusCode, "application/json", responseMessage);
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
        server_.send(405, "text/plain", "Method Not Allowed");
        return;
    }

    String requestBody = server_.arg("plain");
    if (requestBody.length() == 0) {
        server_.send(400, "text/plain", "Bad Request: Empty body");
        return;
    }

    // Parse JSON error data
    StaticJsonDocument<512> doc;
    DeserializationError error = deserializeJson(doc, requestBody);
      if (error) {
        Serial.printf("[WEB] Failed to parse error log JSON: %s\n", error.c_str());
        server_.send(400, "text/plain", "Bad Request: Invalid JSON");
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

    server_.send(200, "text/plain", "Error logged successfully");
}
