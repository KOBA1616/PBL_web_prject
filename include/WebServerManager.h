#ifndef WEBSERVER_MANAGER_H
#define WEBSERVER_MANAGER_H

#include <WebServer.h> // ESP32/Pico WebServer
#include <LittleFS.h>
#include "MotorController.h"
// #include "MotionProcessor.h" // ★削除: 競合の原因となるため無効化
// #include "Logger.h" // Logger disabled
#include "WebContentManager.h" // Include WebContentManager

class WebServerManager {
public:
    WebServerManager(MotorController& motorController); // ★修正: MotionProcessorを削除
    void begin();
    void handleClient();
    
    // Debug mode control
    void enableDebugMode(bool enable);

private:
    WebServer server_;
    MotorController& motorController_;
    // MotionProcessor& motionProcessor_; // ★削除: 競合の原因となるため削除
    // Logger& logger_; // Logger disabled
    WebContentManager webContentManager_; // Add WebContentManager

    void setupRoutes();
    void handleRoot();
    void handleControl();
    void handleLogError();
};

#endif // WEBSERVER_MANAGER_H
