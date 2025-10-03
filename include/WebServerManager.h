#ifndef WEBSOCKET_VERSION_WEBSERVER_MANAGER_H
#define WEBSOCKET_VERSION_WEBSERVER_MANAGER_H

#include <WebServer.h>
#include "WebContentManager.h"
#include "MotorController.h"

// Forward declaration to avoid circular dependency
class WebSocketManager;

class WebServerManager {
public:
    WebServerManager(MotorController& motorController);
    void begin();
    void handleClient();
    bool hasHttpAccess() const;  // Check if HTTP access has occurred
    void setWebSocketManager(WebSocketManager* wsManager);  // Set WebSocket manager reference

private:
    WebServer server_;
    WebContentManager webContentManager_;
    MotorController& motorController_;
    WebSocketManager* webSocketManager_;  // Pointer to WebSocket manager (optional)
    bool http_accessed_;  // Flag to track HTTP access

    void setupRoutes();
    void handleRoot();
    void handleNotFound();
    void handleControl();
};

#endif // WEBSOCKET_VERSION_WEBSERVER_MANAGER_H
