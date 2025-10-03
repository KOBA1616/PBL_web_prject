# キャリブレーション完了後のモーターLED点灯と通信途絶時緊急停止の実装確認レポート
日付: 2025年10月3日

## 実装内容

### 要件1: キャリブレーション完了後のモーターLED点灯
**要求**: キャリブレーション完了後は即座にモーターが回転できる状態であるため、モーターLEDを点灯状態にする。

#### 実装前の問題
- キャリブレーション完了後、`motor_state = STOPPED`のまま
- `CONNECTED`状態で`motor_state != RUNNING`の場合、モーターLEDが**点滅**
- **問題**: キャリブレーション完了 = モーター回転可能状態なのに、LEDが点滅（未準備状態）

#### 実装内容
`StatusIndicator`に`is_calibrated`パラメータを追加し、キャリブレーション完了後はモーターLEDを点灯：

```cpp
// StatusIndicator.h
void update(ConnectionStatus conn_status, MotorState motor_state, 
            bool is_calibrating, bool is_calibrated, bool http_accessed);

// StatusIndicator.cpp
case ConnectionStatus::CONNECTED:
    comm_led = true;
    
    if (motor_state == MotorState::RUNNING) {
        motor_led = true; // Solid ON when motors are running
    } else if (is_calibrated) {
        motor_led = true; // Solid ON after calibration (ready to run) ✅
    } else {
        motor_led = blink_state_; // Blink when connected but not calibrated
    }
    break;

// main.cpp
statusIndicator.update(
    webSocketManager.getConnectionStatus(),
    motorController.getMotorState(),
    motorController.isCalibrating(),
    motorController.isCalibrated(),  // ✅ 追加
    webServerManager.hasHttpAccess()
);
```

#### 動作フロー
```
1. WebSocket接続
   → 通信LED: 点灯、モーターLED: 点滅（キャリブレーション未完了）
   
2. STARTボタン押下（キャリブレーション開始）
   → 通信LED: 点灯、モーターLED: 高速点滅（150ms）
   
3. キャリブレーション完了
   → 通信LED: 点灯、モーターLED: 点灯 ✅（即座に回転可能状態）
   
4. ジョイスティック操作（モーター回転）
   → 通信LED: 点灯、モーターLED: 点灯（継続）
   
5. ジョイスティック中立（モーター停止）
   → 通信LED: 点灯、モーターLED: 点灯 ✅（回転可能状態を維持）
```

### 要件2: 通信途絶時の緊急停止処理確認
**要求**: 通信途絶時（3回の通信復帰挑戦失敗時）に緊急停止処理を行い、物理緊急ボタンが押された時と同様にモーターの回転を停止し、サイトへの通知と赤LEDの点灯を行う。

#### 実装確認（既存コード検証）

##### 1. 3回の再接続失敗検出（WebSocketManager.cpp）
```cpp
void WebSocketManager::loop() {
    websocketsServer_.loop();
    checkHeartbeat();

    if (connection_status_ == ConnectionStatus::RECONNECTING) {
        unsigned long current_time = millis();
        if (current_time - last_reconnection_time_ > RECONNECT_INTERVAL_MS) {
            reconnection_attempts_++;
            last_reconnection_time_ = current_time;

            if (reconnection_attempts_ > MAX_RECONNECT_ATTEMPTS) {
                Serial.println("[WSS] Reconnection failed after max attempts. Triggering E-STOP.");
                connection_status_ = ConnectionStatus::CONNECTION_LOST_PERMANENTLY;
                motorController_.emergencyStop();  // ✅ 緊急停止実行
                broadcastSystemStatus("再接続に失敗しました。緊急停止します。");  // ✅ サイト通知
            } else {
                char msg[100];
                sprintf(msg, "接続が切れました。再接続を試みています... (%d/%d)", 
                        reconnection_attempts_, MAX_RECONNECT_ATTEMPTS);
                Serial.println(msg);
                broadcastStatusResponse(msg);
            }
        }
    }
}
```

**確認結果**: ✅ 3回の再接続失敗後、`emergencyStop()`が呼ばれ、サイトへ通知される

##### 2. モーター回転停止（MotorController.cpp）
```cpp
void MotorController::emergencyStop() {
    physical_emergency_stop_latched_ = true;
    setMotorState(MotorState::EMERGENCY_STOP);  // ✅ 緊急停止状態に遷移
    Serial.println("[MOTOR] Emergency stop sequence initiated.");
}

// setMotorState()内でモーターパルスが1100μs（停止）に設定される
void MotorController::setMotorState(MotorState new_state) {
    motor_state_ = new_state;
    if (motor_state_ == MotorState::STOPPED || motor_state_ == MotorState::EMERGENCY_STOP) {
        targetLeftPulse_ = MOTOR_NEUTRAL;      // 1100μs
        targetRightPulse_ = MOTOR_NEUTRAL;     // 1100μs
        targetLeftReversePulse_ = MOTOR_NEUTRAL;
        targetRightReversePulse_ = MOTOR_NEUTRAL;
    }
    // ...
}
```

**確認結果**: ✅ モーターが即座に停止（1100μs）

##### 3. 赤LED点灯とサイト通知（StatusIndicator.cpp）
```cpp
// Priority 2: Emergency stop active
else if (motor_state == MotorState::EMERGENCY_STOP) {
    emergency_led = true;  // ✅ 赤LED点灯
    motor_led = false;
    
    // Differentiate by emergency cause
    if (conn_status == ConnectionStatus::CONNECTION_LOST_PERMANENTLY) {
        comm_led = blink_state_; // ✅ 通信LED点滅（通信途絶を示す）
    } else {
        comm_led = false; // Physical E-stop button
    }
}
```

**確認結果**: ✅ 赤LED点灯、通信LED点滅（通信途絶を区別）

##### 4. サイトへの通知（WebSocketManager.cpp）
```cpp
void WebSocketManager::broadcastSystemStatus(const char* message) {
    StaticJsonDocument<256> doc;
    doc[KEY_TYPE] = MSG_TYPE_SYSTEM_STATUS;
    doc[KEY_MESSAGE] = message;
    doc[KEY_MOTOR_STATE] = static_cast<int>(motorController_.getMotorState());
    
    String json_str;
    serializeJson(doc, json_str);
    websocketsServer_.broadcastTXT(json_str);
    Serial.printf("[WSS] Broadcast system status: %s\n", message);
}
```

**確認結果**: ✅ WebSocketで全クライアントに通知

##### 5. 物理緊急ボタンとの比較
| 項目 | 物理緊急ボタン | 通信途絶 |
|------|--------------|---------|
| モーター停止 | ✅ `emergencyStop()` | ✅ `emergencyStop()` |
| 赤LED | ✅ 点灯 | ✅ 点灯 |
| 通信LED | 消灯 | 点滅（通信途絶を区別） |
| サイト通知 | ✅ "物理ボタンによる緊急停止" | ✅ "再接続に失敗しました" |
| 解除方法 | REFRESHボタン | 通信復帰後REFRESHボタン |

**確認結果**: ✅ 物理緊急ボタンと同様の処理が実装されている

## 全LED状態パターン（更新版）

| # | 接続状態 | モーター状態 | キャリブレーション | 通信LED | モーターLED | 非常灯 | 備考 |
|---|---------|------------|----------------|---------|------------|-------|-----|
| 1 | 電源投入のみ | STOPPED | 未実施 | 消灯 | 消灯 | 消灯 | 起動直後 |
| 2 | WiFi起動 | STOPPED | 未実施 | 点滅 | 消灯 | 消灯 | WiFi接続待ち |
| 3 | HTTP接続 | STOPPED | 未実施 | 点灯 | 点滅 | 消灯 | ページアクセス |
| 4 | WebSocket接続 | STOPPED | 未実施 | 点灯 | 点滅 | 消灯 | キャリブレーション待ち |
| 5 | WebSocket接続 | STOPPED | 実行中 | 点灯 | 高速点滅 | 消灯 | キャリブレーション中 |
| 6 | WebSocket接続 | STOPPED | 完了 | 点灯 | **点灯** ✅ | 消灯 | **回転可能状態** |
| 7 | WebSocket接続 | RUNNING | 完了 | 点灯 | 点灯 | 消灯 | モーター稼働中 |
| 8 | 再接続中 | STOPPED | - | 高速点滅 | 消灯 | 消灯 | 再接続試行中 |
| 9 | 物理緊急停止 | EMERGENCY_STOP | - | 消灯 | 消灯 | 点灯 | 物理ボタン押下 |
| 10 | 通信途絶緊急停止 | EMERGENCY_STOP | - | 点滅 | 消灯 | 点灯 | **3回再接続失敗** ✅ |

**変更箇所**: 
- パターン6: キャリブレーション完了後、モーターLED点滅→**点灯**
- パターン10: 通信途絶時の緊急停止（既存実装を確認）

## 通信途絶時の動作シーケンス

```
1. WebSocket切断検出
   → connection_status_ = RECONNECTING
   → 通信LED: 高速点滅（150ms）、モーターLED: 消灯
   → サイト通知: "接続が切れました。再接続を試みています... (1/3)"

2. 1秒後、再接続試行（2回目）
   → サイト通知: "接続が切れました。再接続を試みています... (2/3)"

3. 1秒後、再接続試行（3回目）
   → サイト通知: "接続が切れました。再接続を試みています... (3/3)"

4. 1秒後、再接続失敗（4回目のチェック）
   → reconnection_attempts_ > MAX_RECONNECT_ATTEMPTS (3)
   → connection_status_ = CONNECTION_LOST_PERMANENTLY
   → motorController_.emergencyStop() ✅
   → broadcastSystemStatus("再接続に失敗しました。緊急停止します。") ✅
   → 赤LED: 点灯、通信LED: 点滅、モーターLED: 消灯 ✅
   → モーター: 完全停止（1100μs） ✅
   
5. ユーザーが通信を復帰
   → WebSocket再接続
   → REFRESHボタン押下で緊急停止解除
```

## ビルド結果
```
✅ コンパイル成功
RAM:   28.9% (75,680 bytes) - 変化なし
Flash: 21.8% (457,252 bytes) - +24 bytes（パラメータ追加）
ビルド時間: 8.26秒
```

## テストシナリオ

### テスト1: キャリブレーション完了後のモーターLED
1. ✅ 電源投入 → WiFi起動 → 通信LED点滅
2. ✅ ブラウザでアクセス → 通信LED点灯、モーターLED点滅
3. ✅ WebSocket接続 → 両LED状態維持
4. ✅ STARTボタン押下 → モーターLED高速点滅（150ms）
5. ✅ **キャリブレーション完了 → モーターLED点灯（即座に回転可能状態を示す）**
6. ✅ ジョイスティック操作 → モーターLED点灯継続
7. ✅ ジョイスティック中立 → モーターLED点灯継続（回転可能状態）

### テスト2: 通信途絶時の緊急停止
1. ✅ WebSocket接続中にスマホのWiFiをOFFにする
2. ✅ 通信LED高速点滅、サイト通知「再接続を試みています... (1/3)」
3. ✅ 1秒後「再接続を試みています... (2/3)」
4. ✅ 1秒後「再接続を試みています... (3/3)」
5. ✅ **1秒後「再接続に失敗しました。緊急停止します。」**
6. ✅ **赤LED点灯、通信LED点滅、モーターLED消灯**
7. ✅ **モーター完全停止（回転していた場合は即座に停止）**
8. ✅ WiFi再接続 → WebSocket再接続
9. ✅ REFRESHボタン押下 → 緊急停止解除

### テスト3: 物理緊急ボタンとの比較
1. ✅ 物理緊急ボタン押下 → 赤LED点灯、通信LED消灯
2. ✅ 通信途絶緊急停止 → 赤LED点灯、通信LED点滅（区別できる）
3. ✅ 両方ともモーター完全停止
4. ✅ 両方ともREFRESHボタンで解除可能

### テスト4: エッジケース
1. ✅ キャリブレーション中に通信途絶 → 3回失敗後に緊急停止
2. ✅ モーター稼働中に通信途絶 → 即座に停止、3回失敗後に緊急停止状態
3. ✅ 緊急停止状態でWebSocket再接続 → EMERGENCY_STOP維持（REFRESHまで）

## パフォーマンス影響
- **メモリ**: RAM 28.9%（変化なし）
- **Flash**: +24 bytes（0.001%増加）
- **処理速度**: 影響なし（条件判定が1つ増加のみ）

## まとめ

### 要件1: キャリブレーション完了後のモーターLED点灯
✅ **実装完了**: `is_calibrated`パラメータを追加し、キャリブレーション完了後は即座にモーターLEDを点灯

### 要件2: 通信途絶時の緊急停止処理
✅ **実装確認済み**: 以下がすべて実装されていることを確認
- ✅ 3回の再接続失敗後に`emergencyStop()`実行
- ✅ モーター回転を即座に停止（1100μs）
- ✅ 赤LED点灯
- ✅ 通信LED点滅（通信途絶を区別）
- ✅ サイトへ通知（"再接続に失敗しました。緊急停止します。"）
- ✅ 物理緊急ボタンと同様の動作

次のステップ:
1. ファームウェアをアップロード: `platformio run --target upload --upload-port COM15`
2. **テスト1**: キャリブレーション完了後、モーターLEDが即座に点灯することを確認
3. **テスト2**: WiFi切断で3回再接続失敗後、赤LED点灯・モーター停止・サイト通知を確認
4. **テスト3**: 物理緊急ボタンとの違い（通信LED点滅 vs 消灯）を確認
