#include "MotionProcessor.h"
#include "MotorController.h" // MotorControllerへのアクセスが必要なためインクルード
#include <Arduino.h> // Serial.printlnなどのため

MotionProcessor::MotionProcessor(MotorController& motorController) : mc(motorController) {
    // コンストラクタ
}

void MotionProcessor::processJoystickData(int x, int y) {
    // ★無効化: この経路は使用しない（WebServerManagerで直接drive()を呼ぶため）
    Serial.printf("[MOTION] ★DEPRECATED PATH★ processJoystickData called: x=%d, y=%d (IGNORED)\n", x, y);
    Serial.println("[MOTION] This path is deprecated. Using direct drive() call instead.");
    return;
}

void MotionProcessor::processCommand(const String& command) {
    Serial.print("Processing Command: ");
    Serial.println(command);
    if (command == "start") {
        // ★無効化: この経路は使用しない
        Serial.println("[MOTION] Start command received (DEPRECATED PATH - IGNORED)");
    } else if (command == "stop") {
        // ★無効化: この経路は使用しない
        Serial.println("[MOTION] Stop command received (DEPRECATED PATH - IGNORED)");
    } else {
        Serial.print("[MOTION] Unknown command (DEPRECATED PATH): ");
        Serial.println(command);
    }
}
