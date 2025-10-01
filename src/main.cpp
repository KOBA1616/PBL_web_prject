// File: main.cpp
#include <Arduino.h>
#include <WiFi.h>        // For Pico W WiFi
#include "MotorController.h" // Include the MotorController header
// #include "MotionProcessor.h" // ★削除: 競合の原因となるため無効化
// #include <LittleFS.h>    // For reading HTML file from filesystem (used by WebServerManager)
#include "WebServerManager.h" // Include the new WebServerManager header
// #include "Logger.h"           // Logger disabled

const char *AP_SSID = "PBL_server";
const char *AP_PASSWORD = "PBL_pass";

// GPIO definitions for motors (passed to MotorController)
const int LEFT_MOTOR_PIN = 18;
const int LEFT_MOTOR_reverse_PIN = 19;
const int RIGHT_MOTOR_PIN = 20;
const int RIGHT_MOTOR_reverse_PIN = 21;

// LED pin definition (Pico W built-in LED)
const int LED_PIN = LED_BUILTIN; // Built-in LED on Pico W

// Status LED pin definitions
const int WHITE_LED_1_PIN = 5;    // 通信準備状況表示
const int WHITE_LED_2_PIN = 8;    // 正常運転状況表示  
const int RED_LED_PIN = 9;        // 異常停止状態表示

// Create MotorController instance (no logger)
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN);

// MotionProcessor instance removed - using direct drive() calls instead

// Create WebServerManager instance (MotorController only)
WebServerManager webServerManager(motorController);

// System status enumeration
enum SystemStatus {
    STATUS_BOOTING,        // 起動中
    STATUS_COMM_READY,     // 通信準備完了
    STATUS_NORMAL_OP,      // 正常運転中
    STATUS_ERROR_STOP      // 異常停止
};

SystemStatus currentStatus = STATUS_BOOTING;

// LED control functions
void initStatusLEDs() {
    pinMode(WHITE_LED_1_PIN, OUTPUT);
    pinMode(WHITE_LED_2_PIN, OUTPUT);
    pinMode(RED_LED_PIN, OUTPUT);
    
    // 初期状態：全LED消灯
    digitalWrite(WHITE_LED_1_PIN, LOW);
    digitalWrite(WHITE_LED_2_PIN, LOW);
    digitalWrite(RED_LED_PIN, LOW);
}

void updateStatusLEDs() {
    switch (currentStatus) {
        case STATUS_BOOTING:
            // 起動中：赤LED点滅
            {
                static unsigned long lastBlink = 0;
                static bool redState = false;
                if (millis() - lastBlink > 500) {
                    redState = !redState;
                    digitalWrite(RED_LED_PIN, redState ? HIGH : LOW);
                    digitalWrite(WHITE_LED_1_PIN, LOW);
                    digitalWrite(WHITE_LED_2_PIN, LOW);
                    lastBlink = millis();
                }
            }
            break;
            
        case STATUS_COMM_READY:
            // 通信準備完了：白LED1点灯、他消灯
            digitalWrite(WHITE_LED_1_PIN, HIGH);
            digitalWrite(WHITE_LED_2_PIN, LOW);
            digitalWrite(RED_LED_PIN, LOW);
            break;
            
        case STATUS_NORMAL_OP:
            // 正常運転中：白LED1,2両方点灯、赤LED消灯
            digitalWrite(WHITE_LED_1_PIN, HIGH);
            digitalWrite(WHITE_LED_2_PIN, HIGH);
            digitalWrite(RED_LED_PIN, LOW);
            break;
            
        case STATUS_ERROR_STOP:
            // 異常停止：赤LED点灯、白LED消灯
            digitalWrite(WHITE_LED_1_PIN, LOW);
            digitalWrite(WHITE_LED_2_PIN, LOW);
            digitalWrite(RED_LED_PIN, HIGH);
            break;
    }
}

void setup() {
    Serial.begin(115200);    

    // 最優先でLEDを点滅させて起動を確認
    pinMode(LED_BUILTIN, OUTPUT);
    
    // ステータスLED初期化
    initStatusLEDs();
    currentStatus = STATUS_BOOTING;
    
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
    bool serial_opened_once = false; // 一度でもSerialが開けたかを記録    // シリアル通信の待機時間を5秒に短縮
    while (!Serial && (millis() - serial_timeout < 5000)) { // 5秒で打ち切り
        delay(50);
    }if (Serial) {
        serial_opened_once = true;
        Serial.println();
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.println("!!! PICO W BOOTING - BASIC SERIAL TEST NOW !!!");
        Serial.println("!!! ESC POWER DETECTED - EXTENDED BOOT SEQUENCE !!!");
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.flush();
    } else {        // 5秒で開かなかった場合、すぐにシリアルなしモードに移行
        unsigned long extended_timeout = millis();
        while(millis() - extended_timeout < 5000) { // 15秒→5秒に短縮
            digitalWrite(LED_BUILTIN, HIGH);
            delay(400); // 短縮された待機時間
            digitalWrite(LED_BUILTIN, LOW);
            delay(100);
            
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
          // 5秒待ってもシリアルが開けない場合は、シリアルなしモードで継続
        if (!serial_opened_once) {
            // ESC電源時の特別処理：シリアルなしでも動作継続
            // LED点滅パターンで「シリアルなし動作モード」を表示
            for (int i = 0; i < 3; i++) { // 6回→3回に短縮
                digitalWrite(LED_BUILTIN, HIGH);
                delay(100); // 150ms→100msに短縮
                digitalWrite(LED_BUILTIN, LOW);
                delay(100);
            }
        }
    }    // シリアル通信の可否に関わらず、セットアップ処理を継続（ESC電源対応）
    if (serial_opened_once) {
        Serial.println("[INFO] Serial port successfully opened.");
        Serial.println("Serial Test: Setup complete. Minimal functions.");
        Serial.println("[BOOT] System booting...");
        Serial.println("[POWER] LED turned ON - System powered up successfully.");
        Serial.println("[POWER] 5-second timeout mode - quick startup completed.");
        Serial.println("[MOTOR] Motor controller initializing...");
    }

    // LED設定：電源投入時に点灯（シリアル有無に関わらず）
    digitalWrite(LED_PIN, HIGH); // LED点灯

    motorController.attach(); // シリアル有無に関わらず初期化
    
    // モーター初期化完了後、通信準備状態に移行
    currentStatus = STATUS_COMM_READY;
    
    // ESCキャリブレーションとパルス信号は手動実行のみ（自動実行しない）
    if (serial_opened_once) {
        Serial.println("[MOTOR] Servos attached. Pulse signals will start when Start button is pressed.");
        Serial.println("[LED] Status changed to COMM_READY - Communication ready.");
        Serial.println("[WIFI] AP initialization starting...");
    }    WiFi.mode(WIFI_AP);

    // カスタムIPアドレスを設定
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    // Wi-Fi AP起動処理をリトライ機能付きで強化
    int retry_count = 0;
    const int max_retries = 5; // 最大5回リトライ
    bool ap_started = WiFi.softAP(AP_SSID, AP_PASSWORD);
    while (!ap_started && retry_count < max_retries) {
        retry_count++;
        if (serial_opened_once) {
            Serial.printf("[ERROR] AP setup failed! Retrying... (%d/%d)\n", retry_count, max_retries);
        }
        delay(1000); // 1秒待機
        ap_started = WiFi.softAP(AP_SSID, AP_PASSWORD);
    }

    if (ap_started) {
        if (serial_opened_once) {
            Serial.print("PBL_server at IP: ");
            Serial.println(WiFi.softAPIP());
            Serial.println("[WEB] HTTP server started.");
            Serial.println("[LED] Status changed to NORMAL_OP - System fully operational.");
        }
        
        // Wi-Fi起動成功：正常運転状態に移行
        currentStatus = STATUS_NORMAL_OP;
        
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
            Serial.println("[FATAL] AP setup failed after multiple retries!");
            Serial.println("[LED] Status changed to ERROR_STOP - Critical error.");
        }
        
        // Wi-Fi設定失敗：異常停止状態に移行
        currentStatus = STATUS_ERROR_STOP;
        
        // Wi-Fi設定失敗時は連続短点滅でエラー表示
        while (true) {
            digitalWrite(LED_PIN, HIGH);
            delay(200);
            digitalWrite(LED_PIN, LOW);
            delay(200);
            updateStatusLEDs(); // 異常停止LEDも表示
        }
    }
    if (serial_opened_once) {
        Serial.println("[SETUP] Setup complete!");
    }
}

void loop() {
    // ★削除: Wi-Fi接続監視と自動再接続処理を削除
    // 運用中のAP再起動は、かえってシステムを不安定にするリスクがあるため。
    // 起動時のリトライで十分な堅牢性を確保済み。
    /*
    static unsigned long lastWifiCheck = 0;
    const unsigned long wifiCheckInterval = 5000; // 5秒ごとにチェック

    if (millis() - lastWifiCheck > wifiCheckInterval) {
        lastWifiCheck = millis();
        if (WiFi.softAPgetStationNum() == 0 && WiFi.softAPIP() == IPAddress(0,0,0,0)) {
            Serial.println("[WIFI] AP seems to be down. Attempting to restart...");
            
            // AP再起動処理
            WiFi.mode(WIFI_AP);
            IPAddress local_IP(192, 168, 42, 1);
            IPAddress gateway(192, 168, 42, 1);
            IPAddress subnet(255, 255, 255, 0);
            WiFi.softAPConfig(local_IP, gateway, subnet);

            if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
                Serial.println("[WIFI] AP restarted successfully.");
                webServerManager.begin(); // Webサーバーも再起動
            } else {
                Serial.println("[WIFI] AP restart failed.");
            }
        }
    }
    */

    // ステータスLEDの更新
    updateStatusLEDs();
    
    // システム状態の監視と異常検知
    static unsigned long lastStatusCheck = 0;
    if (millis() - lastStatusCheck > 1000) { // 1秒ごとにチェック
        lastStatusCheck = millis();
        
        // Wi-Fi AP状態をチェック
        if (currentStatus == STATUS_NORMAL_OP && WiFi.softAPIP() == IPAddress(0,0,0,0)) {
            currentStatus = STATUS_ERROR_STOP;
            if (Serial) {
                Serial.println("[ERROR] Wi-Fi AP failed - Status changed to ERROR_STOP");
            }
        }
        
        // モーター状態やその他の異常もここで検知可能
        // 例：モーターコントローラーにエラー検知機能があれば
        // if (motorController.hasError()) {
        //     currentStatus = STATUS_ERROR_STOP;
        // }
    }

    webServerManager.handleClient(); // この中で接続監視も実行される
    
    // ★重要: ESCへの確実なパルス供給のため、update()を高頻度で呼び出し
    motorController.update(); // パルス信号の継続的な出力とスムージング処理
    
    // LED status indication based on system state (built-in LED)
    static unsigned long lastLedUpdate = 0; // Initialize to 0 to allow immediate first update
    static bool ledState = true; // Start with LED on
    static bool firstRun = true; // Flag to handle first run
    unsigned long currentTime = millis();

    // On first run, ensure LED is on and set proper timer
    if (firstRun) {
        digitalWrite(LED_PIN, HIGH);
        ledState = true;
        lastLedUpdate = currentTime;
        firstRun = false;
    }
    
    // 内蔵LEDはモーターキャリブレーション状態のみ表示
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
    
    // delayを削除してloop()の実行頻度を最大化（ESCパルス供給のため）
    // Serial.println("Serial Test: Pico W is alive in minimal mode!"); // Comment out for potentially better performance
    // delay(1000); // Comment out or significantly reduce for better server responsiveness
}
