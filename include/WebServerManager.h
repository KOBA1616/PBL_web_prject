#ifndef WEBSERVER_MANAGER_H
#define WEBSERVER_MANAGER_H

#include <WebServer.h> // ESP32/Pico WebServer
#include <LittleFS.h>
#include "MotorController.h"
// #include "Logger.h" // Logger disabled
#include "WebContentManager.h" // Include WebContentManager

class WebServerManager {
public:
    WebServerManager(MotorController& motorController); // Updated constructor (no logger)
    void begin();
    void handleClient();
    
    // Debug mode control
    void enableDebugMode(bool enable);

private:
    WebServer server_;
    MotorController& motorController_;
    // Logger& logger_; // Logger disabled
    WebContentManager webContentManager_; // Add WebContentManager

    void setupRoutes();
    void handleRoot();
    void handleControl();
    void handleLogError();
};

#endif // WEBSERVER_MANAGER_H
