#include "MotionProcessor.h"
#include "MotorController.h" // MotorControllerへのアクセスが必要なためインクルード
#include <Arduino.h> // Serial.printlnなどのため

MotionProcessor::MotionProcessor(MotorController& motorController) : mc(motorController) {
    // コンストラクタ
}

void MotionProcessor::processJoystickData(int x, int y) {
    // ジョイスティックの座標 (x, y) を処理し、モーター制御指令を生成する
    // x, y は中心が0,0で、例えば -100 から 100 の範囲と仮定

    // TODO: 座標から各モーターへのパルス数と方向を計算するロジックを実装
    // この例では、単純なマッピングを行います。
    // 左モーター: y + x
    // 右モーター: y - x

    // 実際のパルス数や方向への変換はMotorController側で行うか、
    // ここで計算してMotorControllerのより低レベルな関数を呼ぶかを検討。
    // ここでは、MotorControllerに速度と方向を渡すインターフェースを想定。

    Serial.print("Processing Joystick Data: x=");
    Serial.print(x);
    Serial.print(", y=");
    Serial.println(y);

    // MotorController の drive メソッドなどを呼び出す
    // mc.drive(speedLeft, directionLeft, speedRight, directionRight);
    // または、より具体的なパルス制御メソッドを呼び出す
    // mc.setMotorPulse(MOTOR_LEFT, pulseLeft, dirLeft);
    // mc.setMotorPulse(MOTOR_RIGHT, pulseRight, dirRight);

    // 仮の処理：x,yの値をそのままモーターの速度として設定する（要調整）
    // 方向はyの正負で判断し、xで左右のバランスを取る
    // これは非常に単純な例であり、実際のロボットの機構に合わせて調整が必要です。

    if (y == 0 && x == 0) {
        mc.stopMotors();
        return;
    }

    // 簡単なミキシングロジックの例
    int motorSpeedLeft = y + x;
    int motorSpeedRight = y - x;

    // 速度を適切な範囲にクリッピング（例：-255 から 255）
    motorSpeedLeft = constrain(motorSpeedLeft, -255, 255);
    motorSpeedRight = constrain(motorSpeedRight, -255, 255);

    bool dirLeft = motorSpeedLeft >= 0; // true: 前進, false: 後退
    bool dirRight = motorSpeedRight >= 0; // true: 前進, false: 後退

    int pulseLeft = abs(motorSpeedLeft);
    int pulseRight = abs(motorSpeedRight);

    // MotorControllerの新しいインターフェースに合わせて呼び出し
    // 例: mc.setRawPulse(pulseLeft, dirLeft, pulseRight, dirRight);
    // このsetRawPulseがMotorControllerに実装される想定
    mc.setRawPulse(pulseLeft, dirLeft, pulseRight, dirRight); // この関数はMotorController.cppで定義・修正が必要
}

void MotionProcessor::processCommand(const String& command) {
    Serial.print("Processing Command: ");
    Serial.println(command);
    if (command == "start") {
        // スタート処理（必要であれば）
        // 通常、ジョイスティックデータが送られてくれば動き出すので、
        // 明示的なスタートコマンドは不要かもしれない。
        // もし状態管理が必要ならここで行う。
        Serial.println("Start command received");
        // mc.enableMotors(); // モーターを有効化するような処理があれば
    } else if (command == "stop") {
        mc.stopMotors();
        Serial.println("Stop command received. Motors stopped.");
    } else {
        Serial.print("Unknown command: ");
        Serial.println(command);
    }
}
