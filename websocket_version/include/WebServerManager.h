#ifndef WEBSERVER_MANAGER_H
#define WEBSERVER_MANAGER_H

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

#endif // WEBSERVER_MANAGER_H
