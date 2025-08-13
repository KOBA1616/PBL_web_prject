#include "WebSocketManager.h"
#include <ArduinoJson.h>
#include <vector>

WebSocketManager::WebSocketManager(MotorController& motorController)
    : websocketsServer_(81),
      motorController_(motorController),
      controller_num_(255),
      controller_active_(false),
      last_ping_time_(0) {
    // Initialize pong times
    for (int i = 0; i < WEBSOCKETS_SERVER_CLIENT_MAX; ++i) {
        last_pong_times_[i] = 0;
    }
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
    checkHeartbeat();
}

void WebSocketManager::checkHeartbeat() {
    unsigned long current_time = millis();
    // Time to send a new ping?
    if (current_time - last_ping_time_ > PING_INTERVAL_MS) {
        last_ping_time_ = current_time;

        // Find all connected clients
        std::vector<uint8_t> clients;
        websocketsServer_.getClients(clients);

        // Send a ping to all connected clients
        for (uint8_t num : clients) {
            // If we haven't received a pong since the last ping, the client is lagging.
            // PONG_TIMEOUT_MS is the grace period.
            if (last_pong_times_[num] != 0 && (current_time - last_pong_times_[num] > PING_INTERVAL_MS + PONG_TIMEOUT_MS)) {
                Serial.printf("[WSS] Client #%u timed out. Disconnecting.\n", num);
                websocketsServer_.disconnect(num);
                continue; // Don't ping a client we are disconnecting
            }
            websocketsServer_.sendTXT(num, "{\"action\":\"ping\"}");
        }
    }
}

void WebSocketManager::onWebSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
    switch (type) {
        case WStype_DISCONNECTED:
            Serial.printf("[WSS] Client #%u disconnected.\n", num);
            last_pong_times_[num] = 0; // Clear pong time
            if (controller_active_ && num == controller_num_) {
                Serial.println("[WSS] Controller has disconnected. Stopping motors and releasing control.");
                motorController_.stopMotors();
                controller_active_ = false;
                controller_num_ = 255;
            }
            break;
        case WStype_CONNECTED: {
            IPAddress ip = websocketsServer_.remoteIP(num);
            Serial.printf("[WSS] Client #%u connected from %d.%d.%d.%d\n", num, ip[0], ip[1], ip[2], ip[3]);
            last_pong_times_[num] = millis(); // Initialize pong time
            websocketsServer_.sendTXT(num, "{\"status\":\"Connected to WebSocket server\"}");
            break;
        }
        case WStype_TEXT: {
            // Received a message, so client is alive. Update their pong time.
            last_pong_times_[num] = millis();

            StaticJsonDocument<256> doc;
            DeserializationError error = deserializeJson(doc, payload, length);

            if (error) {
                websocketsServer_.sendTXT(num, "{\"error\":\"Invalid JSON\"}");
                return;
            }

            const char* action = doc["action"];
            if (action == nullptr) {
                websocketsServer_.sendTXT(num, "{\"error\":\"Action not specified\"}");
                return;
            }

            // Handle pong separately from control commands
            if (strcmp(action, "pong") == 0) {
                // Already updated pong time above, so just return.
                return;
            }

            // Check for control permission for actions that require it
            if (strcmp(action, "joystick") == 0 || strcmp(action, "start") == 0 || strcmp(action, "stop") == 0) {
                if (controller_active_ && num != controller_num_) {
                    websocketsServer_.sendTXT(num, "{\"error\":\"Device is busy with another controller.\"}");
                    return;
                }
                if (!controller_active_) {
                    Serial.printf("[WSS] Client #%u has taken control.\n", num);
                }
                controller_active_ = true;
                controller_num_ = num;
            }

            // Process actions
            if (strcmp(action, "joystick") == 0) {
                if (doc.containsKey("x") && doc.containsKey("y")) {
                    float joystick_x = doc["x"];
                    float joystick_y = doc["y"];
                    float joystick_radius = doc.containsKey("max_d") ? doc["max_d"].as<float>() : DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
                    motorController_.drive(joystick_x, joystick_y, joystick_radius);
                }
            } else if (strcmp(action, "start") == 0) {
                Serial.println("[WSS] Received start command.");
                motorController_.calibrateESCs();
                websocketsServer_.sendTXT(num, "{\"status\":\"ESCs calibrated\", \"calibrated\": true}");
            } else if (strcmp(action, "stop") == 0) {
                Serial.println("[WSS] Received stop command.");
                motorController_.stopMotors();
                websocketsServer_.sendTXT(num, "{\"status\":\"Motors stopped\", \"calibrated\": true}");
            }
            break;
        }
        default:
            break;
    }
}
