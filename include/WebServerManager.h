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
    WebContentManager webContentManager_; // Add WebContentManager    // ★追加: 複数デバイス接続制御のためのメンバー変数
    String currentControllerIP_;           // 現在制御中のデバイスのIPアドレス
    unsigned long lastActivityTime_;       // 最後のアクティビティ時刻
    bool isControllerActive_;              // コントローラーがアクティブかどうか
    static const unsigned long CONTROLLER_TIMEOUT_MS = 15000; // ★修正: 15秒でタイムアウト
      // ★追加: 接続監視とSTOP自動送信のためのメンバー変数
    bool lastMotorState_;                  // 前回のモーター状態
    unsigned long lastConnectionCheck_;    // 最後の接続チェック時刻
    static const unsigned long CONNECTION_CHECK_INTERVAL = 10000; // ★修正: 10秒間隔で接続チェック（ちらつき軽減）

    void setupRoutes();
    void handleRoot();
    void handleControl();
    void handleLogError();
      // ★追加: 複数デバイス制御のためのメソッド
    bool isCurrentController(const String& clientIP);
    bool canBecomeController(const String& clientIP);
    void setCurrentController(const String& clientIP);
    void releaseController();
    void handleDeviceBusy();
    
    // ★追加: 接続監視とSTOP自動送信のためのメソッド
    void checkConnectionAndAutoStop();
    void sendAutoStopCommand();
    bool isClientConnected(const String& clientIP);
};

#endif // WEBSERVER_MANAGER_H
