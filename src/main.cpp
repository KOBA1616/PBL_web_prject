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
    for (int i = 0; i < 10; ++i) { // 10回点滅（0.5秒周期）
        digitalWrite(LED_BUILTIN, HIGH);
        delay(250);
        digitalWrite(LED_BUILTIN, LOW);
        delay(250);
    }


    // Serial.begin直後に強制的に何か出力し、シリアルポートが開くのを少し待つ
    unsigned long serial_timeout = millis();
    bool serial_opened_once = false; // 一度でもSerialが開けたかを記録

    // 最初の3秒はSerialが開くのを待つ
    while (!Serial && (millis() - serial_timeout < 3000)) {
        delay(10);
    }

    if (Serial) {
        serial_opened_once = true;
        Serial.println();
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.println("!!! PICO W BOOTING - BASIC SERIAL TEST NOW !!!");
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.flush();
    } else {
        // 最初の3秒で開かなかった場合、LEDを低速点滅（1秒周期）でエラー表示開始
        while(true) { // このループはシリアルが開くまで、またはタイムアウトまで続く
            digitalWrite(LED_BUILTIN, HIGH);
            delay(500);
            digitalWrite(LED_BUILTIN, LOW);
            delay(500);
            // ループ内で再度Serialのオープンを試みる（ユーザーがモニターを開いた場合などに対応）
            if (Serial && !serial_opened_once) {
                 serial_opened_once = true;
                 Serial.println();
                 Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
                 Serial.println("!!! SERIAL PORT OPENED AFTER WAITING (SLOW BLINK) !!!");
                 Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
                 Serial.flush();
                 break; // シリアルが開けたらエラー点滅ループを抜ける
            }
            if (millis() - serial_timeout > 10000 && !serial_opened_once) { // 総合で10秒待ってもダメなら諦める
                // 10秒待ってもシリアルが開けない場合、超高速点滅で致命的エラーを示す
                while(true) {
                    digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
                    delay(50);
                }
            }
        }
    }

    // シリアルが開けた場合のみ、通常のセットアップ処理を続ける
    if (serial_opened_once) {
        Serial.println("[INFO] Serial port successfully opened.");
    } else {
        // このケースは上記のループで超高速点滅に移行しているはず
        // 万が一ここまで来た場合（ありえないはずだが）、何もしない（LEDはエラー点滅中）
        return; // setupを中断
    }

    // LED設定：電源投入時に点灯（元の処理）
    // pinMode(LED_PIN, OUTPUT); // LED_PINがLED_BUILTINと同じならこの行は重複
    digitalWrite(LED_PIN, HIGH); // LED点灯

    Serial.println("Serial Test: Setup complete. Minimal functions.");
    Serial.println("[BOOT] System booting...");
    Serial.println("[POWER] LED turned ON - System powered up successfully.");
    Serial.println("[MOTOR] Motor controller initializing...");
    motorController.attach(); // Attach should also use logger if it has messages
    
    // ESCキャリブレーションとパルス信号は手動実行のみ（自動実行しない）
    Serial.println("[MOTOR] Motor controller attached. Pulse signals and ESC calibration must be started manually via web interface.");    Serial.println("[WIFI] AP initialization starting...");
    WiFi.mode(WIFI_AP);

    // カスタムIPアドレスを設定
    IPAddress local_IP(192, 168, 42, 1);
    IPAddress gateway(192, 168, 42, 1);
    IPAddress subnet(255, 255, 255, 0);
    WiFi.softAPConfig(local_IP, gateway, subnet);

    if (WiFi.softAP(AP_SSID, AP_PASSWORD)) {
        Serial.print("[WIFI] AP started successfully: ");
        Serial.print(AP_SSID);
        Serial.print(" at IP: ");
        Serial.println(WiFi.softAPIP());
        // WiFiアクセスポイントモードで起動した場合、Pico WのIPアドレスは 192.168.42.1 になります。
        // クライアントデバイス（PCやスマートフォン）を SSID "PBL_server" に接続後、
        // ブラウザで http://192.168.42.1/ にアクセスすると、Webインターフェースが表示されます。
        // 正確なIPアドレスは上記のシリアル出力で確認してください。
        webServerManager.begin(); 
    } else {
        Serial.println("[ERROR] AP setup failed!");
        while (true) {
            delay(1000);
        }
    }
    Serial.println("[SETUP] Setup complete!");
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
