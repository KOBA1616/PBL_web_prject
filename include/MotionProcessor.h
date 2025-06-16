#ifndef MOTION_PROCESSOR_H
#define MOTION_PROCESSOR_H

#include <Arduino.h>

// Forward declaration
class MotorController;


class MotionProcessor {
public:
    MotionProcessor(MotorController& motorController);

    // ジョイスティック座標を処理
    // x, y: ジョイスティックの中心を0とした座標値
    void processJoystickData(int x, int y);

    // コマンドを処理
    // "start", "stop" コマンドを処理
    void processCommand(const String& command);

private:
    MotorController& mc; // MotorControllerへの参照
};

#endif // MOTION_PROCESSOR_H
