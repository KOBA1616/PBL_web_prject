#include "MotorController.h"
#include <Arduino.h> // For Serial, delay, map, constrain

// ESC Pulse definitions from header are used as defaults or can be overridden.
// We will use the member variables initialized by constructor or defaults.

MotorController::MotorController(int left_motor_pin, int left_motor_reverse_pin, int right_motor_pin, int right_motor_reverse_pin)
    : left_motor_pin_(left_motor_pin), left_motor_reverse_pin_(left_motor_reverse_pin),
      right_motor_pin_(right_motor_pin), right_motor_reverse_pin_(right_motor_reverse_pin),
      calibrated_(false),
      can_run_motors_(false), // ★ 追加: can_run_motors_ を false で初期化
      needs_zero_command_reset_(false), // ★追加: 安全再開フラグ
      pulse_signals_started_(false), // ★ 追加: パルス信号開始フラグを false で初期化
      lastCommandTime_(0), // Initialize lastCommandTime_
      lastNonZeroCommandTime_(0), // Initialize lastNonZeroCommandTime_
      isMotorActive_(false), // Initialize isMotorActive_
      currentLeftPulse_(DEFAULT_ESC_PULSE_STOP_US),  // 待機状態で1100μs
      currentRightPulse_(DEFAULT_ESC_PULSE_STOP_US), // 待機状態で1100μs
      targetLeftPulse_(DEFAULT_ESC_PULSE_STOP_US),   // 待機状態で1100μs
      targetRightPulse_(DEFAULT_ESC_PULSE_STOP_US),  // 待機状態で1100μs
      currentLeftReversePulse_(REVERSE_SIGNAL_OFF_US),
      currentRightReversePulse_(REVERSE_SIGNAL_OFF_US),
      targetLeftReversePulse_(REVERSE_SIGNAL_OFF_US),
      targetRightReversePulse_(REVERSE_SIGNAL_OFF_US),
      esc_pulse_stop_us_(DEFAULT_ESC_PULSE_STOP_US),
      esc_pulse_forward_high_us_(DEFAULT_ESC_PULSE_FORWARD_HIGH_US),
      esc_pulse_reverse_high_us_(DEFAULT_ESC_PULSE_REVERSE_HIGH_US) {
    // Initialization, if any, beyond attaching pins
}

void MotorController::attach() {
    leftMotor_.attach(left_motor_pin_);
    leftMotorReverse_.attach(left_motor_reverse_pin_);
    rightMotor_.attach(right_motor_pin_);
    rightMotorReverse_.attach(right_motor_reverse_pin_);

    // ★ 変更: 起動時はパルス信号を送信しない（Servoオブジェクトのアタッチのみ）
    // パルス信号は startPulseSignals() が呼ばれてから開始する
    currentLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    currentRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    targetLeftPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    targetRightPulse_ = DEFAULT_ESC_PULSE_STOP_US;
    currentLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    currentRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;    lastCommandTime_ = millis(); // Initialize on attach
    Serial.println("[MOTOR] Servos attached. Pulse signals will start when Start button is pressed.");
}

// ★ 追加: パルス信号開始メソッド
void MotorController::startPulseSignals() {
    if (!pulse_signals_started_) {
        // Set motors to stop state (1100μs) and reverse signals OFF
        leftMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        rightMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        
        pulse_signals_started_ = true;
        Serial.println("[MOTOR] Pulse signals started. ESCs set to standby (1100μs), reverse signals OFF.");
    } else {
        // ★追加: 既に開始されている場合も状態をリセット（Stop→Start時の確実な復帰）
        leftMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        rightMotor_.writeMicroseconds(DEFAULT_ESC_PULSE_STOP_US);
        rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
        Serial.println("[MOTOR] Pulse signals re-initialized. ESCs reset to standby for restart.");
    }
}

// Implementation matches header declaration (with default arguments)
void MotorController::calibrateESCs(uint16_t max_pulse, uint16_t min_pulse, uint16_t neutral_pulse) {
    // ★ 追加: キャリブレーション開始時にパルス信号を開始
    startPulseSignals();
      Serial.println("[MOTOR] Starting ESC calibration sequence...");// Step 1: Sending MAX pulse
    Serial.printf("[MOTOR] Step 1: Sending MAX pulse (%dus).\n", max_pulse);
    leftMotor_.writeMicroseconds(max_pulse);
    leftMotorReverse_.writeMicroseconds(max_pulse);
    rightMotor_.writeMicroseconds(max_pulse);
    rightMotorReverse_.writeMicroseconds(max_pulse);
    delay(2000); // Delay from reference after MAX    // Step 2: Sending MIN pulse
    Serial.printf("[MOTOR] Step 2: Sending MIN pulse (%dus).\n", min_pulse);
    leftMotor_.writeMicroseconds(min_pulse);
    leftMotorReverse_.writeMicroseconds(min_pulse);
    rightMotor_.writeMicroseconds(min_pulse);
    rightMotorReverse_.writeMicroseconds(min_pulse);
    delay(3000); // Delay from reference after MIN    // Step 3: Sending NEUTRAL pulse to forward motors, OFF to reverse signals
    Serial.printf("[MOTOR] Step 3: Sending NEUTRAL pulse (%dus) to forward, OFF (%dus) to reverse.\n", neutral_pulse, REVERSE_SIGNAL_OFF_US);
    leftMotor_.writeMicroseconds(neutral_pulse);
    leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    rightMotor_.writeMicroseconds(neutral_pulse);
    rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);    // After calibration, motors should be at neutral and targets reflect this
    currentLeftPulse_ = neutral_pulse;
    currentRightPulse_ = neutral_pulse;
    targetLeftPulse_ = neutral_pulse;
    targetRightPulse_ = neutral_pulse;
    currentLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    currentRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;    Serial.println("[MOTOR] ESC calibration sequence complete.");
    calibrated_ = true; // Set calibration flag
    can_run_motors_ = true; // Enable motor driving after successful calibration
    delay(1000); // Give ESCs time to settle
}

// Implementation matches header declaration (with default arguments)
void MotorController::drive(float joystick_x, float joystick_y, float joystick_radius) {
    bool isZeroCommand = (abs(joystick_x) < 0.1 && abs(joystick_y) < 0.1);

    // ★改良: タイムアウトからの安全な再開シーケンス
    if (needs_zero_command_reset_) {
        if (isZeroCommand) {
            Serial.println("[MOTOR] ★SAFETY RESET★ Zero command received. Motor control is re-enabled.");
            needs_zero_command_reset_ = false;
            can_run_motors_ = true; // ★追加: 安全リセット完了時にモーター駆動を再有効化
        } else {
            Serial.println("[MOTOR] ★SAFETY LOCK★ Waiting for zero command to re-enable motors after timeout.");
            // ゼロコマンドを受け取るまで、いかなるモーター操作も無視する
            // ただし、タイムアウトカウンターがリセットされないように、lastCommandTime_は更新する
            lastCommandTime_ = millis();
            return;
        }
    }

    if (!isCalibrated()) {
        Serial.println("[MOTOR] Drive command received but ESCs not calibrated. Ignoring.");
        return;
    }

    // ★修正: can_run_motors_チェックを改良
    // 同じ座標での継続送信時に停止する問題を解決
    if (!can_run_motors_) {
        Serial.printf("[MOTOR] Drive command received but motors disabled. calibrated=%s needs_reset=%s\n", 
                      isCalibrated() ? "true" : "false", 
                      needs_zero_command_reset_ ? "true" : "false");
        return;
    }

    // Safety bounds checking to prevent division by zero or invalid values
    if (joystick_radius <= 0) {
        Serial.println("[MOTOR] Invalid joystick_radius, using default");
        joystick_radius = DEFAULT_MAX_JOYSTICK_DISPLACEMENT;
    }
    
    float norm_y = joystick_y / joystick_radius; // Positive Y (down) = positive norm_y = reverse
    float norm_x = joystick_x / joystick_radius;

    // Apply stricter bounds checking
    norm_y = constrain(norm_y, -1.2, 1.2); // Allow slight overflow for robustness
    norm_x = constrain(norm_x, -1.2, 1.2);
    
    // Final normalization to ensure exact -1.0 to 1.0 range
    norm_y = constrain(norm_y, -1.0, 1.0);
    norm_x = constrain(norm_x, -1.0, 1.0);

    // ★削除: パフォーマンス向上のため、高頻度で出力されるデバッグ情報をコメントアウト
    /*
    // デバッグ情報を追加：座標系の確認
    Serial.printf("[MOTOR] Raw input joystick_x=%.2f joystick_y=%.2f norm_x=%.2f norm_y=%.2f\n", 
                  joystick_x, joystick_y, norm_x, norm_y);
    // ★追加: ジョイスティック座標系の詳細デバッグ
    Serial.printf("[MOTOR] ★COORDINATE DEBUG★ joystick_x=%.3f joystick_y=%.3f joystick_radius=%.3f\n", 
                  joystick_x, joystick_y, joystick_radius);
    Serial.printf("[MOTOR] ★NORMALIZATION★ norm_x=%.3f norm_y=%.3f (before motor logic)\n", 
                  norm_x, norm_y);
    */

    // Check if this is a zero command (joystick at center) with improved threshold
    // bool isZeroCommand = (abs(norm_x) < 0.05 && abs(norm_y) < 0.05); // デッドゾーンを少し拡大
    // ★修正: isZeroCommandの再定義を削除し、関数の先頭で定義したものを使用する
    isZeroCommand = (abs(norm_x) < 0.05 && abs(norm_y) < 0.05);
    
    // ★追加: 継続送信デバッグ情報
    static float lastNormX = 0, lastNormY = 0;
    static unsigned long lastPositionChangeTime = 0;
    unsigned long currentTime = millis();
    
    bool positionChanged = (abs(norm_x - lastNormX) > 0.01) || (abs(norm_y - lastNormY) > 0.01);
    if (positionChanged) {
        lastPositionChangeTime = currentTime;
        lastNormX = norm_x;
        lastNormY = norm_y;
        Serial.printf("[MOTOR] ★POSITION CHANGED★ New position: (%.3f, %.3f)\n", norm_x, norm_y);
    } else if (!isZeroCommand) {
        // 同じ座標での継続送信を記録
        unsigned long samePositionDuration = currentTime - lastPositionChangeTime;
        if (samePositionDuration > 1000) { // 1秒以上同じ位置
            static unsigned long lastSamePositionLog = 0;
            if (currentTime - lastSamePositionLog > 2000) // 2秒間隔でログ
                Serial.printf("[MOTOR] ★SAME POSITION CONTINUE★ (%.3f, %.3f) for %.1fs - SHOULD CONTINUE ROTATING\n", 
                             norm_x, norm_y, (float)samePositionDuration / 1000.0);
                lastSamePositionLog = currentTime;
        }
    }    // ★改良: より確実で安全な停止処理システム
    // currentTime変数を共通で使用
    
    if (!isZeroCommand) {
        // 非ゼロコマンド（ジョイスティック操作中）
        lastNonZeroCommandTime_ = currentTime;
        isMotorActive_ = true;
        
        // ★修正: Stop後の自動復帰を無効化して、明確な動作フローを保証
        // Stopボタン後はStartボタンでのみ復帰可能にする
        if (!can_run_motors_) {
            Serial.println("[MOTOR] ★STOP STATE★ Joystick input ignored. Press START button to re-enable motors.");
            Serial.printf("[MOTOR] ★STOP STATE★ Ignored command: x=%.3f, y=%.3f -> norm_x=%.3f, norm_y=%.3f\n", 
                         joystick_x, joystick_y, norm_x, norm_y);
            return; // ★追加: Stopステート時はジョイスティック入力を完全に無視
        }
        
        lastCommandTime_ = currentTime;
        
        // デバッグ情報（2秒間隔に短縮）
        static unsigned long lastDebugTime = 0;
        if (currentTime - lastDebugTime > 2000) {
            Serial.printf("[MOTOR] ★ACTIVE★ norm_x=%.3f norm_y=%.3f can_run=%s calibrated=%s\n", 
                          norm_x, norm_y, can_run_motors_ ? "true" : "false",
                          calibrated_ ? "true" : "false");
            lastDebugTime = currentTime;
        }
    } else {
        // ゼロコマンド（ジョイスティック中央・停止指示）
        lastCommandTime_ = currentTime; // タイムアウト防止
        
        if (isMotorActive_) {
            // ★修正: グリッチ保護時間を大幅短縮して即座に停止
            const unsigned long GLITCH_PROTECTION_MS = 10; // 50ms→10msに大幅短縮（ほぼ即座の停止）
            
            if (currentTime - lastNonZeroCommandTime_ < GLITCH_PROTECTION_MS) {
                // 微小な通信途絶の保護（10ms未満は無視）
                Serial.printf("[MOTOR] Glitch protection: %.0fms remaining\n", 
                             (float)(GLITCH_PROTECTION_MS - (currentTime - lastNonZeroCommandTime_)));
                return; // 処理を継続（停止しない）
            } else {
                // ★重要: ほぼ即座に停止モードに移行
                Serial.println("[MOTOR] ★IMMEDIATE STOP INITIATED★ Zero command confirmed - fast response");
                isMotorActive_ = false;
                // 注意: ここでreturnしない（停止処理を実行するため）
            }
        }
    }
      // ★重要: タイムスタンプ更新（非ゼロコマンドの場合のみ）
    if (!isZeroCommand) {
        lastCommandTime_ = millis();
    }    // ★修正: 徐々停止機能の改良（確実な停止）
    // ジョイスティックが中央に戻った場合、急激な停止ではなく徐々に減速
    static float gradualStopFactor = 1.0;
    static unsigned long stopStartTime = 0;
    
    if (isZeroCommand && !isMotorActive_) {
        // 徐々停止モードの開始/継続
        if (stopStartTime == 0) {
            stopStartTime = currentTime;
            Serial.println("[MOTOR] ★RAPID STOP★ Starting ultra-fast deceleration");
        }
        
        // 50ms かけて迅速に停止（200ms→50msに大幅短縮）
        const unsigned long GRADUAL_STOP_DURATION_MS = 50;
        unsigned long stopElapsed = currentTime - stopStartTime;
        
        if (stopElapsed < GRADUAL_STOP_DURATION_MS) {
            // 迅速に減速（1.0 → 0.0）
            gradualStopFactor = 1.0 - ((float)stopElapsed / (float)GRADUAL_STOP_DURATION_MS);
            gradualStopFactor = max(0.0f, gradualStopFactor); // 下限0.0
            Serial.printf("[MOTOR] Rapid stop: factor=%.3f, elapsed=%lums\n", gradualStopFactor, stopElapsed);
        } else {
            // 完全停止：確実にゼロに設定
            gradualStopFactor = 0.0;
            if (stopElapsed < GRADUAL_STOP_DURATION_MS + 50) { // 1回だけログ出力
                Serial.println("[MOTOR] ★RAPID STOP COMPLETE★ - Forcing zero output in 50ms");
            }
            
            // ★追加: 完全停止時は目標値も確実にゼロに設定
            targetLeftPulse_ = esc_pulse_stop_us_;
            targetRightPulse_ = esc_pulse_stop_us_;
            targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
            targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
        }
    } else {
        // 通常動作時は減速ファクターをリセット
        if (gradualStopFactor != 1.0 || stopStartTime != 0) {
            Serial.println("[MOTOR] Resetting rapid stop factor - returning to normal operation");
        }
        gradualStopFactor = 1.0;
        stopStartTime = 0;
    }// Motor control logic:
    // Joystick coordinate system: positive Y = down = reverse, negative Y = up = forward
    // We want: positive forward_power = forward motion, negative forward_power = reverse motion
    // So we invert norm_y to convert joystick coordinates to motor coordinates
    float forward_power = -norm_y;  // Convert joystick: up(-Y) -> forward(+), down(+Y) -> reverse(-)
    float turn_power = norm_x;    // 修正された差動ステアリング計算
    // 左上：左カーブ前進、真左：その場左旋回（左逆回転最大）、左下：左カーブ後進
    // 右上：右カーブ前進、真右：その場右旋回（右逆回転最大）、右下：右カーブ後進
    float left_power, right_power;
    
    if (abs(forward_power) < 0.1) {
        // ほぼ横方向のみ：その場旋回モード
        if (turn_power > 0) {
            // 真右：その場右旋回（左前進最大、右逆回転最大）
            left_power = 1.0;
            right_power = -1.0;
        } else if (turn_power < 0) {
            // 真左：その場左旋回（左逆回転最大、右前進最大）
            left_power = -1.0;
            right_power = 1.0;
        } else {
            // 中央：停止
            left_power = 0;
            right_power = 0;
        }
    } else {
        // 前進/後進時：カーブ旋回モード
        // 旋回側のモーターを減速してカーブを描く
        float turn_factor = abs(turn_power);
        
        if (turn_power > 0) {
            // 右旋回：右モーターを減速
            left_power = forward_power;
            right_power = forward_power * (1.0 - turn_factor);
        } else if (turn_power < 0) {
            // 左旋回：左モーターを減速
            left_power = forward_power * (1.0 - turn_factor);
            right_power = forward_power;
        } else {
            // 直進
            left_power = forward_power;
            right_power = forward_power;
        }
    }    // パワー値を制限
    left_power = constrain(left_power, -1.0, 1.0);
    right_power = constrain(right_power, -1.0, 1.0);

    // ★追加: 徐々停止ファクターを適用
    left_power *= gradualStopFactor;
    right_power *= gradualStopFactor;

    // ★削除: パフォーマンス向上のため、高頻度で出力されるデバッグ情報をコメントアウト
    /*
    // デバッグ情報：パワー計算結果
    Serial.printf("[MOTOR] forward_power=%.2f turn_power=%.2f left_power=%.2f right_power=%.2f (gradualFactor=%.3f)\n", 
                  forward_power, turn_power, left_power, right_power, gradualStopFactor);
    */
    
    // 逆回転制御の判定：forward_powerが負の時のみ逆回転
    bool is_reverse_mode = (forward_power < 0);
    
    // 左モーターの信号計算
    if (left_power == 0) {
        // 停止: 1100μsパルス（停止信号）
        targetLeftPulse_ = esc_pulse_stop_us_; // 1100μs
        targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US; // 1100μs = OFF
    } else {
        // パワーの絶対値でパルス幅を計算（旋回時の負のパワーも正転で処理）
        float abs_left_power = abs(left_power);
        targetLeftPulse_ = map(abs_left_power * 100, 0, 100, DEFAULT_ESC_PULSE_NEUTRAL_US, esc_pulse_forward_high_us_);
        
        // 逆回転信号は前進/後進モードでのみ制御
        if (is_reverse_mode) {
            targetLeftReversePulse_ = REVERSE_SIGNAL_ON_US; // 1940μs = ON（逆回転方向）
            Serial.printf("[MOTOR] LEFT REVERSE MODE - abs_power=%.2f forward_pulse=%dus reverse_pulse=%dus\n", 
                          abs_left_power, targetLeftPulse_, targetLeftReversePulse_);
        } else {
            targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US; // 1100μs = OFF
        }
    }

    // 右モーターの信号計算
    if (right_power == 0) {
        // 停止: 1100μsパルス（停止信号）
        targetRightPulse_ = esc_pulse_stop_us_; // 1100μs
        targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US; // 1100μs = OFF
    } else {
        // パワーの絶対値でパルス幅を計算（旋回時の負のパワーも正転で処理）
        float abs_right_power = abs(right_power);
        targetRightPulse_ = map(abs_right_power * 100, 0, 100, DEFAULT_ESC_PULSE_NEUTRAL_US, esc_pulse_forward_high_us_);
        
        // 逆回転信号は前進/後進モードでのみ制御
        if (is_reverse_mode) {
            targetRightReversePulse_ = REVERSE_SIGNAL_ON_US; // 1940μs = ON（逆回転方向）
            Serial.printf("[MOTOR] RIGHT REVERSE MODE - abs_power=%.2f forward_pulse=%dus reverse_pulse=%dus\n", 
                          abs_right_power, targetRightPulse_, targetRightReversePulse_);
        } else {
            targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US; // 1100μs = OFF
        }
    }    
    // パルス値の制限
    targetLeftPulse_ = constrain(targetLeftPulse_, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
    targetRightPulse_ = constrain(targetRightPulse_, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
    targetLeftReversePulse_ = constrain(targetLeftReversePulse_, REVERSE_SIGNAL_OFF_US, REVERSE_SIGNAL_ON_US);
    targetRightReversePulse_ = constrain(targetRightReversePulse_, REVERSE_SIGNAL_OFF_US, REVERSE_SIGNAL_ON_US);
    
    lastCommandTime_ = millis(); // Update last command time
    
    // デバッグログ：後進時の反転信号確認
    if (left_power < 0 || right_power < 0) {
        // Serial.printf("[MOTOR] REVERSE detected - L_power:%.2f R_power:%.2f L_rev:%dus R_rev:%dus\n", 
        //               left_power, right_power, targetLeftReversePulse_, targetRightReversePulse_);
    }
      // ★削除: パフォーマンス向上のため、高頻度で出力されるデバッグ情報をコメントアウト
      // Serial.printf("[MOTOR] ★TARGET SET★ L=%dus L_rev=%dus R=%dus R_rev=%dus (will be output by update())\n", 
      //             targetLeftPulse_, targetLeftReversePulse_, targetRightPulse_, targetRightReversePulse_);
}

void MotorController::stopMotors() {
    // ★ 追加: パルス信号が開始されていない場合は何もしない
    if (!pulse_signals_started_) {
        Serial.println("[MOTOR] stopMotors called but pulse signals not started. Ignoring.");
        return;
    }
    
    Serial.println("[MOTOR] Stopping motors (setting targets and current to neutral/OFF).");
    targetLeftPulse_ = esc_pulse_stop_us_;
    targetRightPulse_ = esc_pulse_stop_us_;
    targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;  // 反転信号をOFF(1100μs)に設定
    targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US; // 反転信号をOFF(1100μs)に設定
    
    // For immediate stop, also force current pulse and write
    currentLeftPulse_ = esc_pulse_stop_us_;
    currentRightPulse_ = esc_pulse_stop_us_;
    currentLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    currentRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    leftMotor_.writeMicroseconds(esc_pulse_stop_us_);
    leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    rightMotor_.writeMicroseconds(esc_pulse_stop_us_);
    rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    
    lastCommandTime_ = millis(); // Update last command time as this is a command
    lastNonZeroCommandTime_ = 0; // Reset non-zero command time
    isMotorActive_ = false; // Reset motor active flag
    
    // ★修正: Stopボタン時の状態管理を改善
    // キャリブレーション状態は保持し、モーター動作のみ一時停止
    // can_run_motors_ は false にするが、needs_zero_command_reset_ は設定しない
    can_run_motors_ = false; // モーター駆動を一時停止
    // needs_zero_command_reset_ = true; // ★削除: 手動停止時は安全リセットを要求しない
    
    Serial.printf("[MOTOR] ★STOP COMPLETE★ calibrated=%s, can_run=%s, needs_reset=%s, pulse_started=%s\n",
                 calibrated_ ? "true" : "false",
                 can_run_motors_ ? "true" : "false", 
                 needs_zero_command_reset_ ? "true" : "false",
                 pulse_signals_started_ ? "true" : "false");
    Serial.println("[MOTOR] Motors stopped. Calibration state preserved. Press Start to re-enable.");
}

// ★削除: setRawPulse メソッドを完全削除（競合の原因となるため）
// void MotorController::setRawPulse(...) - REMOVED

void MotorController::update() {
    // ★ 追加: パルス信号が開始されていない場合は何もしない
    if (!pulse_signals_started_) {
        return;
    }    // ★修正: シンプルなタイムアウト処理
    // 非ゼロコマンド送信中は3秒間完全に反応がない場合のみ停止
    // 同じ座標の継続送信では停止しない
    unsigned long currentTime = millis();
    unsigned long timeSinceLastCommand = currentTime - lastCommandTime_;
    
    // 3秒間完全に反応がない場合のみタイムアウト
    if (timeSinceLastCommand > COMMAND_TIMEOUT_MS) {
        // isMotorActive_ フラグが true の場合のみタイムアウト処理を実行
        if (isMotorActive_) {
            Serial.printf("[MOTOR] ★TIMEOUT★ Communication lost for %.2f seconds. Stopping motors for safety.\n", (float)timeSinceLastCommand / 1000.0);
            
            // ターゲットを安全な停止値に設定
            targetLeftPulse_ = esc_pulse_stop_us_;
            targetRightPulse_ = esc_pulse_stop_us_;
            targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
            targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
            
            // ★変更: タイムアウト時は即座にモーターを非アクティブ化
            isMotorActive_ = false;
            
            // ★修正: タイムアウトによる安全リセットの条件を緩和
            // 通信タイムアウトの場合のみ安全リセットを要求
            // Stopボタンでの手動停止とは区別する
            needs_zero_command_reset_ = true;
            can_run_motors_ = false; // ★追加: タイムアウト時はモーター駆動も無効化
            
            Serial.println("[MOTOR] ★TIMEOUT SAFETY★ - Zero command required for restart");
            
            // タイムアウト後も通信が回復すれば再開できるよう、lastCommandTime_を更新
            lastCommandTime_ = currentTime;
        }
    }

    bool changed = false;

    // ★修正: スムージング処理の簡素化と確実なパルス出力
    // 差分が小さい場合は即座に一致、差分が大きい場合でも高速に追従
    
    // Smooth left motor pulse
    if (currentLeftPulse_ != targetLeftPulse_) {
        changed = true;
        // 差分が小さい場合は即座に一致させる
        int diff = abs((int)targetLeftPulse_ - (int)currentLeftPulse_);
        if (diff <= 20) { // 20μs以下なら即座に一致
            currentLeftPulse_ = targetLeftPulse_;
        } else {
            // 大きな差分でも高速に追従（50μs/updateに増加）
            if (targetLeftPulse_ > currentLeftPulse_) {
                currentLeftPulse_ = min(targetLeftPulse_, (uint16_t)(currentLeftPulse_ + 50));
            } else {
                currentLeftPulse_ = max(targetLeftPulse_, (uint16_t)(currentLeftPulse_ - 50));
            }
        }
    }

    // Smooth right motor pulse
    if (currentRightPulse_ != targetRightPulse_) {
        changed = true;
        int diff = abs((int)targetRightPulse_ - (int)currentRightPulse_);
        if (diff <= 20) {
            currentRightPulse_ = targetRightPulse_;
        } else {
            if (targetRightPulse_ > currentRightPulse_) {
                currentRightPulse_ = min(targetRightPulse_, (uint16_t)(currentRightPulse_ + 50));
            } else {
                currentRightPulse_ = max(targetRightPulse_, (uint16_t)(currentRightPulse_ - 50));
            }
        }
    }

    // Smooth left motor reverse pulse
    if (currentLeftReversePulse_ != targetLeftReversePulse_) {
        changed = true;
        // 逆回転信号は即座に切り替える（遅延を避ける）
        currentLeftReversePulse_ = targetLeftReversePulse_;
    }

    // Smooth right motor reverse pulse
    if (currentRightReversePulse_ != targetRightReversePulse_) {
        changed = true;
        // 逆回転信号は即座に切り替える（遅延を避ける）
        currentRightReversePulse_ = targetRightReversePulse_;
    }    // ★重要: ESCへの確実なパルス信号出力
    // 変更がない場合でも、定期的にパルス信号を再送信してESCの自動停止を防ぐ
    static unsigned long lastPulseOutput = 0;
    const unsigned long PULSE_REFRESH_INTERVAL = 20; // ★20ms間隔に短縮（より頻繁な送信）
//    
    bool shouldOutputPulse = changed || (currentTime - lastPulseOutput >= PULSE_REFRESH_INTERVAL);
    
    if (shouldOutputPulse) {
        // ★修正: 停止状態の確実な送信
        // ゼロコマンド状態では必ず停止パルスを送信
        uint16_t outputLeftPulse = currentLeftPulse_;
        uint16_t outputRightPulse = currentRightPulse_;
        uint16_t outputLeftReversePulse = currentLeftReversePulse_;
        uint16_t outputRightReversePulse = currentRightReversePulse_;
        
        // ★追加: モーターが非アクティブの場合は強制的に停止パルス
        if (!isMotorActive_) {
            outputLeftPulse = esc_pulse_stop_us_;
            outputRightPulse = esc_pulse_stop_us_;
            outputLeftReversePulse = REVERSE_SIGNAL_OFF_US;
            outputRightReversePulse = REVERSE_SIGNAL_OFF_US;
        }
        
        leftMotor_.writeMicroseconds(outputLeftPulse);
        leftMotorReverse_.writeMicroseconds(outputLeftReversePulse);
        rightMotor_.writeMicroseconds(outputRightPulse);
        rightMotorReverse_.writeMicroseconds(outputRightReversePulse);
        
        lastPulseOutput = currentTime;
        
        if (changed) {
            Serial.printf("[MOTOR] SMOOTHING OUTPUT: L=%dus L_rev=%dus R=%dus R_rev=%dus (active=%s)\n", 
                          outputLeftPulse, outputLeftReversePulse, outputRightPulse, outputRightReversePulse,
                          isMotorActive_ ? "true" : "false");
        } else {
            // 定期的なパルス再送信をログに記録（2秒間隔で）
            static unsigned long lastRefreshLog = 0;
            if (currentTime - lastRefreshLog >= 2000) {
                Serial.printf("[MOTOR] ★PULSE REFRESH★ L=%dus L_rev=%dus R=%dus R_rev=%dus (active=%s)\n", 
                              outputLeftPulse, outputLeftReversePulse, outputRightPulse, outputRightReversePulse,
                              isMotorActive_ ? "true" : "false");
                lastRefreshLog = currentTime;
            }
        }
    }
}

// New method implementation
bool MotorController::isCalibrated() {
    return calibrated_;
}

// New method implementation
bool MotorController::canRunMotors() {
    return can_run_motors_;
}

// ★ 追加: setCanRunMotors メソッドの実装
void MotorController::setCanRunMotors(bool can_run) {
    Serial.printf("[MOTOR] ★setCanRunMotors★ Changing from %s to %s\n", 
                  can_run_motors_ ? "true" : "false", 
                  can_run ? "true" : "false");
    
    can_run_motors_ = can_run;
    if (can_run) {
        Serial.println("[MOTOR] ★ENABLE★ Motor run explicitly enabled.");
        // ★追加: モーター駆動有効化時に安全リセットフラグもクリア
        needs_zero_command_reset_ = false;
        // ★追加: Stop状態からの確実な復帰
        isMotorActive_ = false; // 次のジョイスティック操作で確実に動作開始
        lastNonZeroCommandTime_ = 0; // タイマーリセット
        Serial.println("[MOTOR] ★ENABLE★ Safety reset flag cleared, motor state reset for fresh start.");
        
        // ★追加: 状態確認
        Serial.printf("[MOTOR] ★ENABLE★ Final state: calibrated=%s, can_run=%s, needs_reset=%s\n",
                     calibrated_ ? "true" : "false",
                     can_run_motors_ ? "true" : "false", 
                     needs_zero_command_reset_ ? "true" : "false");
    } else {
        Serial.println("[MOTOR] ★DISABLE★ Motor run explicitly disabled.");
        // モーター駆動が無効化された場合の追加処理は不要
        // stopMotors()での状態管理で十分
    }
}
