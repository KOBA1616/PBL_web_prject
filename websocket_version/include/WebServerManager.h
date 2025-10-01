#ifndef WEBSOCKET_VERSION_WEBSERVER_MANAGER_H
#define WEBSOCKET_VERSION_WEBSERVER_MANAGER_H

#include <WebServer.h>
#include "WebContentManager.h"

class WebServerManager {
public:
    WebServerManager();
    void begin();
    void handleClient();

private:
    WebServer server_;
    WebContentManager webContentManager_;

    void setupRoutes();
    void handleRoot();
    void handleNotFound();
};

#endif // WEBSOCKET_VERSION_WEBSERVER_MANAGER_H
