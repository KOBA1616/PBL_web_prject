// File: main.cpp
#include <Arduino.h>
#include <WiFi.h>        // For Pico W WiFi
#include "MotorController.h" // Include the MotorController header
#include "WebServerManager.h" // Include the new WebServerManager header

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
const int WHITE_LED_1_PIN = 5;    // 通信状態表示
const int WHITE_LED_2_PIN = 8;    // モーター準備状態表示
const int RED_LED_PIN = 9;        // 緊急停止状態表示

// Create MotorController instance (no logger)
MotorController motorController(LEFT_MOTOR_PIN, LEFT_MOTOR_reverse_PIN, RIGHT_MOTOR_PIN, RIGHT_MOTOR_reverse_PIN);

// Create WebServerManager instance (MotorController only)
WebServerManager webServerManager(motorController);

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
    static unsigned long lastBlinkTime = 0;
    static bool blinkState = false;
    unsigned long currentTime = millis();

    // 500msごとに点滅状態を更新
    if (currentTime - lastBlinkTime > 500) {
        lastBlinkTime = currentTime;
        blinkState = !blinkState;
    }

    // --- 赤色LED (緊急停止状態) ---
    // 仕様: 非常停止ボタン押下時、または通信途絶による緊急停止時に点灯
    // 条件: キャリブレーション完了後、かつモーターが走行不可状態
    if (motorController.isCalibrated() && !motorController.canRunMotors()) {
        digitalWrite(RED_LED_PIN, HIGH);
    } else {
        digitalWrite(RED_LED_PIN, LOW);
    }

    // --- 白色LED 1 (通信状態) ---
    // 仕様: クライアント未接続時は点滅、接続時は点灯
    if (WiFi.softAPgetStationNum() > 0) {
        digitalWrite(WHITE_LED_1_PIN, HIGH); // クライアント接続中
    } else {
        digitalWrite(WHITE_LED_1_PIN, blinkState ? HIGH : LOW); // 未接続、点滅
    }

    // --- 白色LED 2 (モーター準備状態) ---
    // 仕様: 未キャリブレーション時は点滅、操作可能状態で点灯
    if (motorController.canRunMotors()) {
        digitalWrite(WHITE_LED_2_PIN, HIGH); // モーター操作可能
    } else if (!motorController.isCalibrated()) {
        digitalWrite(WHITE_LED_2_PIN, blinkState ? HIGH : LOW); // 未キャリブレーション、点滅
    } else {
        digitalWrite(WHITE_LED_2_PIN, LOW); // キャリブレーション済みだが、停止中
    }
}

void setup() {
    Serial.begin(115200);    

    // 最優先でLEDを点滅させて起動を確認
    pinMode(LED_BUILTIN, OUTPUT);
    
    // ステータスLED初期化
    initStatusLEDs();
    
    // 仕様: セットアップ中は白色LED1が点滅
    for (int i = 0; i < 10; ++i) { // 5秒間点滅
        digitalWrite(WHITE_LED_1_PIN, HIGH);
        delay(250);
        digitalWrite(WHITE_LED_1_PIN, LOW);
        delay(250);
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
    while (!Serial && (millis() - serial_timeout < 5000)) { // 5秒で打ち切り
        delay(50);
    }
    if (Serial) {
        serial_opened_once = true;
        Serial.println();
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.println("!!! PICO W BOOTING - HOVERCRAFT SYSTEM     !!!");
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.flush();
    } else {
        // シリアルが開かない場合も処理を継続
    }

    if (serial_opened_once) {
        Serial.println("[BOOT] System booting...");
        Serial.println("[MOTOR] Motor controller initializing...");
    }

    motorController.attach();
    
    if (serial_opened_once) {
        Serial.println("[MOTOR] Servos attached. Pulse signals will start when Start button is pressed.");
        Serial.println("[WIFI] AP initialization starting...");
    }

    WiFi.mode(WIFI_AP);

    // カスタムIPアドレスを設定
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    // Wi-Fi AP起動処理をリトライ機能付きで強化
    int retry_count = 0;
    const int max_retries = 5;
    bool ap_started = WiFi.softAP(AP_SSID, AP_PASSWORD);
    while (!ap_started && retry_count < max_retries) {
        retry_count++;
        if (serial_opened_once) {
            Serial.printf("[ERROR] AP setup failed! Retrying... (%d/%d)\n", retry_count, max_retries);
        }
        delay(1000);
        ap_started = WiFi.softAP(AP_SSID, AP_PASSWORD);
    }

    if (ap_started) {
        if (serial_opened_once) {
            Serial.print("PBL_server at IP: ");
            Serial.println(WiFi.softAPIP());
            Serial.println("[WEB] HTTP server started.");
        }
        
        // LEDを3回短く点滅させてWi-Fi起動完了を表示
        for (int i = 0; i < 3; i++) {
            digitalWrite(LED_BUILTIN, LOW);
            delay(100);
            digitalWrite(LED_BUILTIN, HIGH);
            delay(100);
        }
        webServerManager.begin(); 
    } else {
        if (serial_opened_once) {
            Serial.println("[FATAL] AP setup failed after multiple retries!");
        }
        
        // Wi-Fi設定失敗時は赤色LEDと内蔵LEDを点滅させてエラー表示
        while (true) {
            digitalWrite(RED_LED_PIN, HIGH);
            digitalWrite(LED_PIN, HIGH);
            delay(200);
            digitalWrite(RED_LED_PIN, LOW);
            digitalWrite(LED_PIN, LOW);
            delay(200);
        }
    }
    if (serial_opened_once) {
        Serial.println("[SETUP] Setup complete!");
    }
}

void loop() {
    // 新しいLEDステータス更新関数を呼び出し
    updateStatusLEDs();

    webServerManager.handleClient();
    
    motorController.update();
    
    // 内蔵LEDはモーターキャリブレーション状態のみ表示
    static unsigned long lastLedUpdate = 0;
    static bool ledState = false;
    unsigned long currentTime = millis();
    
    if (motorController.isCalibrated()) {
        if (!ledState) {
            digitalWrite(LED_PIN, HIGH);
            ledState = true;
        }
    } else {
        if (currentTime - lastLedUpdate >= 500) {
            ledState = !ledState;
            digitalWrite(LED_PIN, ledState ? HIGH : LOW);
            lastLedUpdate = currentTime;
        }
    }
}