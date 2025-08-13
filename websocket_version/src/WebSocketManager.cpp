#include "WebSocketManager.h"
#include <ArduinoJson.h>

WebSocketManager::WebSocketManager(MotorController& motorController)
    : websocketsServer_(81), motorController_(motorController) {
}

void WebSocketManager::begin() {
    websocketsServer_.begin();
    websocketsServer_.onEvent([this](uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
        this->onWebSocketEvent(num, type, payload, length);
    });
    Serial.println("[WSS] WebSocket server started on port 81.");
}

void WebSocketManager::loop() {
    websocketsServer_.loop();
}

void WebSocketManager::onWebSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
    switch (type) {
        case WStype_DISCONNECTED:
            Serial.printf("[WSS] Client #%u disconnected.\n", num);
            motorController_.stopMotors(); // Safety stop
            break;
        case WStype_CONNECTED: {
            IPAddress ip = websocketsServer_.remoteIP(num);
            Serial.printf("[WSS] Client #%u connected from %d.%d.%d.%d\n", num, ip[0], ip[1], ip[2], ip[3]);
            websocketsServer_.sendTXT(num, "{\"status\":\"Connected to WebSocket server\"}");
            break;
        }
        case WStype_TEXT: {
            StaticJsonDocument<256> doc;
            DeserializationError error = deserializeJson(doc, payload, length);

            if (error) {
                Serial.print(F("[WSS] deserializeJson() failed: "));
                Serial.println(error.c_str());
                websocketsServer_.sendTXT(num, "{\"error\":\"Invalid JSON\"}");
                return;
            }

            const char* action = doc["action"];
            if (action == nullptr) {
                websocketsServer_.sendTXT(num, "{\"error\":\"Action not specified\"}");
                return;
            }

            if (strcmp(action, "joystick") == 0) {
                if (doc.containsKey("x") && doc.containsKey("y")) {
                    float joystick_x = doc["x"];
                    float joystick_y = doc["y"];
                    // ★修正: max_d (joystick_radius) を取得し、デフォルト値も考慮
                    float joystick_radius = doc.containsKey("max_d") ? doc["max_d"].as<float>() : DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
                    motorController_.drive(joystick_x, joystick_y, joystick_radius);
                }
            } else if (strcmp(action, "start") == 0) {
                Serial.println("[WSS] Received start command.");
                motorController_.calibrateESCs();
                websocketsServer_.sendTXT(num, "{\"status\":\"ESCs calibrated\"}");
            } else if (strcmp(action, "stop") == 0) {
                Serial.println("[WSS] Received stop command.");
                motorController_.stopMotors();
                websocketsServer_.sendTXT(num, "{\"status\":\"Motors stopped\"}");
            }
            break;
        }
        default:
            break;
    }
}
