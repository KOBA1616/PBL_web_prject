// File: main.cpp
#include <Arduino.h>
#include <WiFi.h>        // For Pico W WiFi
#include "MotorController.h" // Include the MotorController header
#include "MotionProcessor.h" // Include the MotionProcessor header
// #include <LittleFS.h>    // For reading HTML file from filesystem (used by WebServerManager)
#include "WebServerManager.h" // Include the new WebServerManager header
// #include "Logger.h"           // Logger disabled

const char *AP_SSID = "PBL_server";
const char *AP_PASSWORD = "PBL_pass";

// GPIO definitions for motors (passed to MotorController)
const int LEFT_MOTOR_PIN = 0;
const int LEFT_MOTOR_reverse_PIN = 1;
const int RIGHT_MOTOR_PIN = 3;
const int RIGHT_MOTOR_reverse_PIN = 4;

// LED pin definition (Pico W built-in LED)
const int LED_PIN = LED_BUILTIN; // Built-in LED on Pico W

// Create MotorController instance (no logger)
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN);

// Create MotionProcessor instance
MotionProcessor motionProcessor(motorController);

// Create WebServerManager instance (with MotionProcessor)
WebServerManager webServerManager(motorController, motionProcessor);

void setup() {
    Serial.begin(115200);    

    // 最優先でLEDを点滅させて起動を確認
    pinMode(LED_BUILTIN, OUTPUT);
    
    // 電源状態チェック - ESC電源の場合は電圧が不安定な可能性
    // 起動時の電源安定化待機（ESC電源対応）
    for (int i = 0; i < 5; ++i) { // 5回点滅で電源安定化待機
        digitalWrite(LED_BUILTIN, HIGH);
        delay(200);
        digitalWrite(LED_BUILTIN, LOW);
        delay(200);
    }
    
    // 電源安定化後に追加待機
    delay(1000);
    
    // 起動確認用の短い点滅
    for (int i = 0; i < 3; ++i) { 
        digitalWrite(LED_BUILTIN, HIGH);
        delay(100);
        digitalWrite(LED_BUILTIN, LOW);
        delay(100);
    }

    // Serial.begin直後に強制的に何か出力し、シリアルポートが開くのを少し待つ
    unsigned long serial_timeout = millis();
    bool serial_opened_once = false; // 一度でもSerialが開けたかを記録

    // ESC電源時はシリアル通信が不安定な場合があるため、待機時間を延長
    while (!Serial && (millis() - serial_timeout < 5000)) { // 3秒→5秒に延長
        delay(50); // 10ms→50msに延長（ESC電源時の安定性向上）
    }    if (Serial) {
        serial_opened_once = true;
        Serial.println();
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.println("!!! PICO W BOOTING - BASIC SERIAL TEST NOW !!!");
        Serial.println("!!! ESC POWER DETECTED - EXTENDED BOOT SEQUENCE !!!");
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.flush();
    } else {
        // ESC電源時はシリアル通信なしでも動作継続を許可
        // 最初の5秒で開かなかった場合、LEDを低速点滅（1秒周期）でシリアル待機表示
        unsigned long extended_timeout = millis();
        while(millis() - extended_timeout < 15000) { // 15秒まで待機（ESC電源対応）
            digitalWrite(LED_BUILTIN, HIGH);
            delay(800); // より長い点灯時間で安定性表示
            digitalWrite(LED_BUILTIN, LOW);
            delay(200); // 短い消灯時間で待機状態表示
            
            // ループ内で再度Serialのオープンを試みる
            if (Serial && !serial_opened_once) {
                 serial_opened_once = true;
                 Serial.println();
                 Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
                 Serial.println("!!! SERIAL PORT OPENED AFTER WAITING (ESC POWER) !!!");
                 Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
                 Serial.flush();
                 break; // シリアルが開けたらエラー点滅ループを抜ける
            }
        }
        
        // 15秒待ってもシリアルが開けない場合は、シリアルなしモードで継続
        if (!serial_opened_once) {
            // ESC電源時の特別処理：シリアルなしでも動作継続
            // LED点滅パターンで「シリアルなし動作モード」を表示
            for (int i = 0; i < 6; i++) {
                digitalWrite(LED_BUILTIN, HIGH);
                delay(150);
                digitalWrite(LED_BUILTIN, LOW);
                delay(150);
            }
            // この場合、serial_opened_onceはfalseのまま
        }
    }    // シリアル通信の可否に関わらず、セットアップ処理を継続（ESC電源対応）
    if (serial_opened_once) {
        Serial.println("[INFO] Serial port successfully opened.");
        Serial.println("Serial Test: Setup complete. Minimal functions.");
        Serial.println("[BOOT] System booting...");
        Serial.println("[POWER] LED turned ON - System powered up successfully.");
        Serial.println("[POWER] ESC power source detected - extended boot sequence completed.");
        Serial.println("[MOTOR] Motor controller initializing...");
    }

    // LED設定：電源投入時に点灯（シリアル有無に関わらず）
    digitalWrite(LED_PIN, HIGH); // LED点灯

    motorController.attach(); // シリアル有無に関わらず初期化
    
    // ESCキャリブレーションとパルス信号は手動実行のみ（自動実行しない）
    if (serial_opened_once) {
        Serial.println("[MOTOR] Servos attached. Pulse signals will start when Start button is pressed.");
        Serial.println("[WIFI] AP initialization starting...");
    }    WiFi.mode(WIFI_AP);

    // カスタムIPアドレスを設定
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
        if (serial_opened_once) {
            Serial.print("PBL_server at IP: ");
            Serial.println(WiFi.softAPIP());
            Serial.println("[WEB] HTTP server started.");
        }
        // LEDを3回短く点滅させてWi-Fi起動完了を表示
        for (int i = 0; i < 3; i++) {
            digitalWrite(LED_PIN, LOW);
            delay(100);
            digitalWrite(LED_PIN, HIGH);
            delay(100);
        }
        webServerManager.begin(); 
    } else {
        if (serial_opened_once) {
            Serial.println("[ERROR] AP setup failed!");
        }
        // Wi-Fi設定失敗時は連続短点滅でエラー表示
        while (true) {
            digitalWrite(LED_PIN, HIGH);
            delay(200);
            digitalWrite(LED_PIN, LOW);
            delay(200);
        }
    }
    if (serial_opened_once) {
        Serial.println("[SETUP] Setup complete!");
    }
}

void loop() {
    webServerManager.handleClient();
    motorController.update(); // Add call to motor controller update for smoothing
      // LED status indication based on system state
    static unsigned long lastLedUpdate = 0; // Initialize to 0 to allow immediate first update
    static bool ledState = true; // Start with LED on
    static bool firstRun = true; // Flag to handle first run
    unsigned long currentTime = millis();    // On first run, ensure LED is on and set proper timer
    if (firstRun) {
        digitalWrite(LED_PIN, HIGH);
        ledState = true;
        lastLedUpdate = currentTime;
        firstRun = false;
    }
    
    if (motorController.isCalibrated()) {
        // Calibrated: Solid LED (always on)
        if (!ledState) {
            digitalWrite(LED_PIN, HIGH);
            ledState = true;
        }
    } else {
        // Not calibrated: Slow blink (1Hz - on for 500ms, off for 500ms)
        if (currentTime - lastLedUpdate >= 500) {
            ledState = !ledState;
            digitalWrite(LED_PIN, ledState ? HIGH : LOW);
            lastLedUpdate = currentTime;
        }
    }
    
    // Serial.println("Serial Test: Pico W is alive in minimal mode!"); // Comment out for potentially better performance
    // delay(1000); // Comment out or significantly reduce for better server responsiveness
}
