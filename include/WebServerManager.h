#ifndef WEBSOCKET_VERSION_WEBSERVER_MANAGER_H
#define WEBSOCKET_VERSION_WEBSERVER_MANAGER_H

#include <WebServer.h>
#include "MotorController.h"

// Forward declaration
class WebSocketManager;

class WebServerManager {
public:
    WebServerManager(MotorController& motorController);
    void begin();
    void handleClient();
    void setWebSocketManager(WebSocketManager* wsManager);

private:
    WebServer server_;
    MotorController& motorController_;
    WebSocketManager* webSocketManager_;

    void setupRoutes();
    void handleRoot();
    void handleNotFound();
    void handleControl();
};

#endif // WEBSOCKET_VERSION_WEBSERVER_MANAGER_H
