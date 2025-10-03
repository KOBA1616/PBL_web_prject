#include "WebServerManager.h"
#include <ArduinoJson.h>

WebServerManager::WebServerManager(MotorController& motorController) 
    : server_(80), motorController_(motorController) {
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
            // Handle action commands (start, stop)
            const char* action = doc["action"].as<const char*>();
            
            if (strcmp(action, "start") == 0) {
                if (!motorController_.isCalibrated()) {
                    motorController_.calibrateESCs();
                    server_.send(200, "application/json", "{\"status\":\"Calibration complete\"}");
                } else {
                    motorController_.resume();
                    server_.send(200, "application/json", "{\"status\":\"Motors started\"}");
                }
            } else if (strcmp(action, "stop") == 0) {
                motorController_.stopMotors();
                server_.send(200, "application/json", "{\"status\":\"Motors stopped\"}");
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
