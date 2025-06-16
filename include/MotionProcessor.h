#ifndef MOTION_PROCESSOR_H
#define MOTION_PROCESSOR_H

#include <Arduino.h>

// ESC/モーターのパルス値定義 (MotorController.h から主要なものを参照または再定義)
// これらは最終的に MotorController 側で管理されるべきだが、計算途中での参照用に一部定義
#define DEFAULT_ESC_PULSE_STOP_US          1100 // 停止時のパルス (ESCニュートラルより低い場合が多い)
#define DEFAULT_ESC_PULSE_NEUTRAL_US       1500 // ESCのニュートラル/アイドルパルス
#define DEFAULT_ESC_PULSE_FORWARD_LOW_US   1520 // 前進開始の最小パルス (ニュートラル直後)
#define DEFAULT_ESC_PULSE_FORWARD_HIGH_US  1900 // 前進最大パワー時のパルス
#define DEFAULT_ESC_PULSE_REVERSE_LOW_US   1480 // 後進開始の最小パルス (ニュートラル直後)
#define DEFAULT_ESC_PULSE_REVERSE_HIGH_US  1100 // 後進最大パワー時のパルス (値は例)

#define REVERSE_SIGNAL_OFF_US 1100 // 反転信号ピンがOFFの時のパルス値 (例: L298NならLOW)
#define REVERSE_SIGNAL_ON_US  1900 // 反転信号ピンがONの時のパルス値 (例: L298NならHIGH)

#define DEFAULT_MAX_JOYSTICK_DISPLACEMENT 100.0f // ジョイスティックの最大変位量
#define ZERO_THRESHOLD 0.05f // ジョイスティック入力がゼロとみなされる閾値
#define ZERO_SIGNAL_IGNORE_MS 200 // 短いゼロ信号を無視する時間(ms)


class MotionProcessor {
public:
    struct MotorCommand {
        uint16_t leftPulse;
        uint16_t rightPulse;
        uint16_t leftReverseSignal;  // REVERSE_SIGNAL_ON_US または REVERSE_SIGNAL_OFF_US
        uint16_t rightReverseSignal; // REVERSE_SIGNAL_ON_US または REVERSE_SIGNAL_OFF_US
        bool active; // モーターがアクティブに駆動されるべきか (ゼロ入力でないか)
    };

    MotionProcessor();

    // ジョイスティック座標を処理
    // x, y: ジョイスティックの中心を0とした座標値。範囲は -max_displacement ～ +max_displacement
    // max_displacement: ジョイスティックの取りうる最大半径 (例: 100.0)
    void processJoystickInput(float x, float y, float max_displacement = DEFAULT_MAX_JOYSTICK_DISPLACEMENT);

    // コマンドを処理 (現在は "start", "stop" を想定)
    // "start" はモーター駆動許可、"stop" はモーター駆動不許可＆停止指示
    void processControlCommand(const String& command);

    const MotorCommand& getMotorCommand() const;
    bool canOverallRunMotors() const; // Start/Stopコマンドによる総合的な駆動許可

private:
    MotorCommand currentMotorCommand_;
    bool overallMotorsEnabled_; // Start/Stopコマンドによる全体的なモーター駆動許可フラグ
    unsigned long lastNonZeroJoystickTime_; // 最後に非ゼロのジョイスティック入力があった時刻

    // ユーティリティ: float版map関数
    float map_float(float val, float in_min, float in_max, float out_min, float out_max);
};

#endif // MOTION_PROCESSOR_H
