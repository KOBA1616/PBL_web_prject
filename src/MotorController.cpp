#include "MotorController.h"
#include <Arduino.h> // For Serial, delay, map, constrain

// ESC Pulse definitions from header are used as defaults or can be overridden.
// We will use the member variables initialized by constructor or defaults.

MotorController::MotorController(int left_motor_pin, int left_motor_reverse_pin, int right_motor_pin, int right_motor_reverse_pin)
    : left_motor_pin_(left_motor_pin), left_motor_reverse_pin_(left_motor_reverse_pin),
      right_motor_pin_(right_motor_pin), right_motor_reverse_pin_(right_motor_reverse_pin),
      calibrated_(false),
      can_run_motors_(false), // ★ 追加: can_run_motors_ を false で初期化
      pulse_signals_started_(false), // ★ 追加: パルス信号開始フラグを false で初期化
      lastCommandTime_(0), // Initialize lastCommandTime_
      lastNonZeroCommandTime_(0), // Initialize lastNonZeroCommandTime_
      isMotorActive_(false), // Initialize isMotorActive_currentLeftPulse_(DEFAULT_ESC_PULSE_STOP_US),  // 待機状態で1100μs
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
    if (!isCalibrated()) {
        Serial.println("[MOTOR] Drive command received but ESCs not calibrated. Ignoring.");
        return;
    }    if (!can_run_motors_) { // ★ 追加: モーター駆動が許可されていない場合は無視
        Serial.println("[MOTOR] Drive command received but motors are not allowed to run (post-stop). Ignoring.");
        // ターゲットパルスを停止状態に維持（stopMotors()が既に設定しているはずだが念のため）
        targetLeftPulse_ = esc_pulse_stop_us_;
        targetRightPulse_ = esc_pulse_stop_us_;
        lastCommandTime_ = millis(); // タイムアウトを防ぐ
        return;
    }// Normalize joystick input to -1.0 to 1.0 range with bounds checking
    // JS coordinate system: positive Y is "down", negative Y is "up"
    // Motor control: positive norm_y = forward, negative norm_y = reverse
    // Since "joystick down" should mean "reverse", we use y_val directly (not -y_val)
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
    norm_x = constrain(norm_x, -1.0, 1.0);    // デバッグ情報を追加：座標系の確認
    Serial.printf("[MOTOR] Raw input joystick_x=%.2f joystick_y=%.2f norm_x=%.2f norm_y=%.2f\n", 
                  joystick_x, joystick_y, norm_x, norm_y);    // Check if this is a zero command (joystick at center) with improved threshold
    bool isZeroCommand = (abs(norm_x) < 0.05 && abs(norm_y) < 0.05); // デッドゾーンを少し拡大
    
    // ★修正: can_run_motors_フラグの再開処理を追加
    if (!can_run_motors_ && !isZeroCommand) {
        // 非ゼロコマンドを受信した場合、モーター駆動を再開許可
        can_run_motors_ = true;
        Serial.println("[MOTOR] Non-zero command received, re-enabling motors after stop.");
    }    // ★修正: 非ゼロコマンドの場合は常にモーターを有効にし、同じ座標でも停止しない
    if (!isZeroCommand) {
        unsigned long currentTime = millis();
        lastNonZeroCommandTime_ = currentTime;
        isMotorActive_ = true;
        lastCommandTime_ = currentTime; // Update last command time
        // 非ゼロコマンドは常に処理を継続
          // 5秒間隔でデバッグ情報を出力（連続出力を避ける）
        static unsigned long lastDebugTime = 0;
        if (currentTime - lastDebugTime > 2000) { // 2秒間隔に短縮
            Serial.printf("[MOTOR] ★CONTINUOUS OPERATION★ norm_x=%.3f norm_y=%.3f lastCommandTime=%lu timeSinceLastCommand=%lu\n", 
                         norm_x, norm_y, lastCommandTime_, currentTime - lastCommandTime_);
            Serial.printf("[MOTOR] Status: isMotorActive=%s can_run_motors=%s isZeroCommand=%s\n",
                         isMotorActive_ ? "true" : "false",
                         can_run_motors_ ? "true" : "false", 
                         isZeroCommand ? "true" : "false");
            lastDebugTime = currentTime;
        }} else if (isZeroCommand && isMotorActive_) {
        // ゼロコマンド（ジョイスティック中央）を受信した場合のみ、短時間無視する機能を適用
        // 微小な途絶を無視するため、無視期間を500msに延長
        unsigned long currentTime = millis();
        const unsigned long EXTENDED_IGNORE_MS = 500; // 微小な途絶を無視
        
        if (currentTime - lastNonZeroCommandTime_ < EXTENDED_IGNORE_MS) {
            // Ignore zero command for extended duration to handle communication glitches
            lastCommandTime_ = currentTime; // Update to prevent timeout
            Serial.printf("[MOTOR] Ignoring zero command during extended ignore period (%.2fms remaining)\n", 
                         (float)(EXTENDED_IGNORE_MS - (currentTime - lastNonZeroCommandTime_)));
            return;
        } else {
            // Zero command after ignore period, stop motors
            Serial.println("[MOTOR] Zero command confirmed after ignore period - stopping motors");
            isMotorActive_ = false;
        }
    }
    
    // 非ゼロコマンドが継続送信されている場合の追加保護
    // 同じ座標でもlastCommandTime_が更新されることを保証
    if (!isZeroCommand) {
        // 追加のタイムスタンプ更新（確実性のため）
        lastCommandTime_ = millis();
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
    }

    // パワー値を制限
    left_power = constrain(left_power, -1.0, 1.0);
    right_power = constrain(right_power, -1.0, 1.0);

    // デバッグ情報：パワー計算結果
    Serial.printf("[MOTOR] forward_power=%.2f turn_power=%.2f left_power=%.2f right_power=%.2f\n", 
                  forward_power, turn_power, left_power, right_power);
    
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
        Serial.printf("[MOTOR] REVERSE detected - L_power:%.2f R_power:%.2f L_rev:%dus R_rev:%dus\n", 
                      left_power, right_power, targetLeftReversePulse_, targetRightReversePulse_);
    }    // パルス値の制限（安全のため）
    targetLeftPulse_ = constrain(targetLeftPulse_, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
    targetRightPulse_ = constrain(targetRightPulse_, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
    targetLeftReversePulse_ = constrain(targetLeftReversePulse_, REVERSE_SIGNAL_OFF_US, REVERSE_SIGNAL_ON_US);
    targetRightReversePulse_ = constrain(targetRightReversePulse_, REVERSE_SIGNAL_OFF_US, REVERSE_SIGNAL_ON_US);
    
    Serial.printf("[MOTOR] ★TARGET SET★ L=%dus L_rev=%dus R=%dus R_rev=%dus (will be output by update())\n", 
                  targetLeftPulse_, targetLeftReversePulse_, targetRightPulse_, targetRightReversePulse_);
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
    currentLeftPulse_ = esc_pulse_stop_us_;    currentRightPulse_ = esc_pulse_stop_us_;
    currentLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    currentRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    leftMotor_.writeMicroseconds(esc_pulse_stop_us_);
    leftMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    rightMotor_.writeMicroseconds(esc_pulse_stop_us_);
    rightMotorReverse_.writeMicroseconds(REVERSE_SIGNAL_OFF_US);
    lastCommandTime_ = millis(); // Update last command time as this is a command
    lastNonZeroCommandTime_ = 0; // Reset non-zero command time
    isMotorActive_ = false; // Reset motor active flag
    can_run_motors_ = false; // ★ 追加: ストップ時にモーター駆動を禁止
}

void MotorController::setRawPulse(int left_pulse, bool left_dir, int right_pulse, bool right_dir) {
    // ★ 追加: パルス信号が開始されていない場合は何もしない
    if (!pulse_signals_started_) {
        Serial.println("[MOTOR] setRawPulse called but pulse signals not started. Ignoring.");
        return;
    }
    
    // This method bypasses smoothing and sets targets directly, then updates current pulses.
    // left_dir: true = 前進, false = 後進
    // right_dir: true = 前進, false = 後進
    
    Serial.printf("[MOTOR] setRawPulse called: L_pulse=%d L_dir=%s R_pulse=%d R_dir=%s\n", 
                  left_pulse, left_dir ? "FWD" : "REV", right_pulse, right_dir ? "FWD" : "REV");
    
    // 左モーターの設定
    if (left_dir) {
        // 前進方向
        targetLeftPulse_ = constrain(left_pulse + esc_pulse_stop_us_, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
        targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
    } else {
        // 後進方向
        targetLeftPulse_ = constrain(left_pulse + esc_pulse_stop_us_, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
        targetLeftReversePulse_ = REVERSE_SIGNAL_ON_US;
    }
    
    // 右モーターの設定
    if (right_dir) {
        // 前進方向
        targetRightPulse_ = constrain(right_pulse + esc_pulse_stop_us_, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
        targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
    } else {
        // 後進方向
        targetRightPulse_ = constrain(right_pulse + esc_pulse_stop_us_, esc_pulse_stop_us_, esc_pulse_forward_high_us_);
        targetRightReversePulse_ = REVERSE_SIGNAL_ON_US;
    }    // 現在値も即座に更新（スムージングをバイパス）
    currentLeftPulse_ = targetLeftPulse_;
    currentLeftReversePulse_ = targetLeftReversePulse_;
    currentRightPulse_ = targetRightPulse_;
    currentRightReversePulse_ = targetRightReversePulse_;
    
    // ★重要: lastCommandTime_を更新してタイムアウトを防ぐ
    lastCommandTime_ = millis();
    
    // 非ゼロコマンドの場合はモーター有効化
    if (left_pulse > 0 || right_pulse > 0) {
        isMotorActive_ = true;
        lastNonZeroCommandTime_ = millis();
        can_run_motors_ = true; // 念のため再有効化
    }
    
    Serial.printf("[MOTOR] setRawPulse targets set: L=%dus L_rev=%dus R=%dus R_rev=%dus lastCommandTime=%lu (will be output by update())\n", 
                  currentLeftPulse_, currentLeftReversePulse_, currentRightPulse_, currentRightReversePulse_, lastCommandTime_);
}

void MotorController::update() {
    // ★ 追加: パルス信号が開始されていない場合は何もしない
    if (!pulse_signals_started_) {
        return;
    }

    // ★修正: シンプルなタイムアウト処理
    // 非ゼロコマンド送信中は2秒間完全に反応がない場合のみ停止
    // 同じ座標の継続送信では停止しない
    unsigned long currentTime = millis();
    unsigned long timeSinceLastCommand = currentTime - lastCommandTime_;
    
    // 2秒間完全に反応がない場合のみタイムアウト
    if (timeSinceLastCommand > COMMAND_TIMEOUT_MS) {
        // モーターが動作状態で、パルス信号が停止状態でない場合は停止処理
        if (targetLeftPulse_ != esc_pulse_stop_us_ || targetRightPulse_ != esc_pulse_stop_us_ || 
            targetLeftReversePulse_ != REVERSE_SIGNAL_OFF_US || targetRightReversePulse_ != REVERSE_SIGNAL_OFF_US) {
            
            Serial.printf("[MOTOR] Communication timeout after %.2f seconds - stopping motors for safety.\n", 
                         (float)timeSinceLastCommand / 1000.0);
            
            targetLeftPulse_ = esc_pulse_stop_us_;
            targetRightPulse_ = esc_pulse_stop_us_;
            targetLeftReversePulse_ = REVERSE_SIGNAL_OFF_US;
            targetRightReversePulse_ = REVERSE_SIGNAL_OFF_US;
            isMotorActive_ = false;
            // can_run_motors_は維持（復帰可能）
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
    }

    // ★重要: ESCへの確実なパルス信号出力
    // 変更がない場合でも、定期的にパルス信号を再送信してESCの自動停止を防ぐ
    static unsigned long lastPulseOutput = 0;
    const unsigned long PULSE_REFRESH_INTERVAL = 50; // 50ms間隔で必ずパルス信号を送信
    
    bool shouldOutputPulse = changed || (currentTime - lastPulseOutput >= PULSE_REFRESH_INTERVAL);
    
    if (shouldOutputPulse) {
        leftMotor_.writeMicroseconds(currentLeftPulse_);
        leftMotorReverse_.writeMicroseconds(currentLeftReversePulse_);
        rightMotor_.writeMicroseconds(currentRightPulse_);
        rightMotorReverse_.writeMicroseconds(currentRightReversePulse_);
        
        lastPulseOutput = currentTime;
        
        if (changed) {
            Serial.printf("[MOTOR] SMOOTHING OUTPUT: L=%dus L_rev=%dus R=%dus R_rev=%dus\n", 
                          currentLeftPulse_, currentLeftReversePulse_, currentRightPulse_, currentRightReversePulse_);
        } else {
            // 定期的なパルス再送信をログに記録（2秒間隔で）
            static unsigned long lastRefreshLog = 0;
            if (currentTime - lastRefreshLog >= 2000) {
                Serial.printf("[MOTOR] ★PULSE REFRESH★ L=%dus L_rev=%dus R=%dus R_rev=%dus\n", 
                              currentLeftPulse_, currentLeftReversePulse_, currentRightPulse_, currentRightReversePulse_);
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
    can_run_motors_ = can_run;
    if (can_run) {
        Serial.println("[MOTOR] Motor run explicitly enabled.");
    } else {
        Serial.println("[MOTOR] Motor run explicitly disabled.");
        // モーター駆動が無効化された場合、安全のためにモーターを停止させる
        // stopMotors(); // ここで stopMotors を呼ぶと、意図しない二重呼び出しやロジックの複雑化を招く可能性あり。
        // WebServerManager側で Start/Stop の状態管理と合わせて呼び出す方が明確かもしれない。
        // 今回はフラグ設定のみに留める。
    }
}

// mapPowerToPulse method is declared in .h but not defined in the provided .cpp.
// If it's intended to be used, its definition should be added.
// For now, the logic is directly in drive().
// int MotorController::mapPowerToPulse(float power, bool is_left_motor) {
//     // Implementation here
// }
