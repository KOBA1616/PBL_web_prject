#ifndef WEBSERVER_MANAGER_H
#define WEBSERVER_MANAGER_H

#include <WebServer.h> // ESP32/Pico WebServer
#include <LittleFS.h>
#include "MotorController.h"
#include "Logger.h" // Include Logger

class WebServerManager {
public:
    // WebServerManager(MotorController& motorController);
    WebServerManager(MotorController& motorController, Logger& logger); // Updated constructor
    void begin();
    void handleClient();

private:
    WebServer server_;
    MotorController& motorController_;
    Logger& logger_; // Add Logger reference

    void setupRoutes();
    void handleRoot();
    void handleControl();
};

#endif // WEBSERVER_MANAGER_H
