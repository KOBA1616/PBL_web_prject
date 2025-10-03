#ifndef WEBSOCKET_VERSION_WEBSERVER_MANAGER_H
#define WEBSOCKET_VERSION_WEBSERVER_MANAGER_H

#include <WebServer.h>
#include "WebContentManager.h"
#include "MotorController.h"

class WebServerManager {
public:
    WebServerManager(MotorController& motorController);
    void begin();
    void handleClient();

private:
    WebServer server_;
    WebContentManager webContentManager_;
    MotorController& motorController_;

    void setupRoutes();
    void handleRoot();
    void handleNotFound();
    void handleControl();
};

#endif // WEBSOCKET_VERSION_WEBSERVER_MANAGER_H
