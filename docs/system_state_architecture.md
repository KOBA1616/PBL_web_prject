# システム状態管理アーキテクチャ

## 📋 概要

このドキュメントでは、新しく導入された`SystemState`構造体による統合状態管理アーキテクチャについて説明します。

## 🎯 背景と目的

### 従来の問題点

1. **状態フラグの分散**
   - `controller_num_`, `controller_active_`, `reconnection_attempts_`などが各クラスに散在
   - 状態の整合性を保証する仕組みが不足
   - デバッグが困難

2. **複雑なパラメータリスト**
   - `StatusIndicator::update()`が6つのパラメータを受け取る
   - 関数呼び出しが冗長で可読性が低い

3. **テストの困難性**
   - 状態を再現するために多数の変数を設定する必要がある
   - モックの作成が煩雑

### 新しいアプローチ

`SystemState`構造体により、すべての状態情報を1つの構造体に集約し、以下を実現:

- ✅ **可読性の向上**: 状態が1箇所に集約され、依存関係が明確
- ✅ **バグの予防**: `isValidState()`で不整合を検出
- ✅ **保守性の向上**: 状態遷移ロジックが構造体メソッドに集約
- ✅ **テスト容易性**: 状態を簡単にモック・再現できる

## 🏗️ アーキテクチャ

### SystemState構造体

```cpp
struct SystemState {
    // Connection state
    ConnectionStatus connection_status;
    uint8_t controller_num;
    bool controller_active;
    int reconnection_attempts;
    unsigned long reconnection_start_time;
    
    // Motor state
    MotorState motor_state;
    bool is_calibrating;
    bool is_calibrated;
    bool first_start_pending;
    bool physical_emergency_latched;
    
    // UI state
    bool http_accessed;
    unsigned long last_command_time;
    
    // Methods
    bool isValidState() const;
    void startReconnection(unsigned long current_time);
    void failReconnection();
    void successReconnection();
    void disconnect();
    void getLEDStates(...) const;
    String getStateDescription() const;
};
```

### 主要メソッド

#### `isValidState()` - 状態の整合性検証

システム状態が論理的に正しいかを検証します。

```cpp
bool isValidState() const {
    // Emergency stop overrides everything
    if (motor_state == MotorState::EMERGENCY_STOP) {
        return connection_status == ConnectionStatus::CONNECTION_LOST_PERMANENTLY 
               || physical_emergency_latched;
    }
    
    // Reduced power only during reconnection
    if (motor_state == MotorState::REDUCED_POWER) {
        return connection_status == ConnectionStatus::RECONNECTING;
    }
    
    // Running requires active connection
    if (motor_state == MotorState::RUNNING) {
        return connection_status == ConnectionStatus::CONNECTED 
               && controller_active 
               && is_calibrated;
    }
    
    return true;
}
```

**検証ルール:**
- 緊急停止 → 接続永久喪失 or 物理ボタン押下
- 低出力運転 → 再接続中
- 運転中 → 接続済み & コントローラアクティブ & キャリブレーション済み

#### `startReconnection()` - 再接続開始

コントローラー切断時に再接続シーケンスを開始します。

```cpp
void startReconnection(unsigned long current_time) {
    connection_status = ConnectionStatus::RECONNECTING;
    reconnection_attempts = 0;
    reconnection_start_time = current_time;
    motor_state = MotorState::REDUCED_POWER;
}
```

#### `failReconnection()` - 再接続失敗

タイムアウト後の緊急停止処理を実行します。

```cpp
void failReconnection() {
    connection_status = ConnectionStatus::CONNECTION_LOST_PERMANENTLY;
    motor_state = MotorState::EMERGENCY_STOP;
    controller_active = false;
    controller_num = 255;
}
```

#### `getLEDStates()` - LED状態計算

システム状態からLED点灯パターンを計算します。

```cpp
void getLEDStates(bool& emergency_led, bool& motor_led, bool& comm_led,
                 bool blink_state, bool fast_blink_state) const {
    // Priority 1: Calibration
    if (is_calibrating) {
        comm_led = true;
        motor_led = fast_blink_state;
        return;
    }
    
    // Priority 2: Emergency
    if (motor_state == MotorState::EMERGENCY_STOP) {
        emergency_led = true;
        comm_led = (connection_status == CONNECTION_LOST_PERMANENTLY) 
                  ? blink_state : false;
        return;
    }
    
    // Priority 3: Normal operation
    // ... (詳細はコード参照)
}
```

## 🔧 使用例

### StatusIndicatorでの使用

**Before (旧方式):**
```cpp
statusIndicator.update(
    webSocketManager.getConnectionStatus(),
    motorController.getMotorState(),
    motorController.isCalibrating(),
    motorController.isCalibrated(),
    motorController.isFirstStartPending(),
    webServerManager.hasHttpAccess()
);
```

**After (新方式):**
```cpp
// 将来的な実装例
SystemState state = systemStateManager.getState();
statusIndicator.update(state);
```

### デバッグでの使用

```cpp
if (!state.isValidState()) {
    Serial.println("[ERROR] Invalid system state!");
    Serial.println(state.getStateDescription().c_str());
}
```

出力例:
```
[ERROR] Invalid system state!
SystemState: Conn=RECON Motor=RUN Cal=Y Ctrl=Y
```

## 🔄 状態遷移図

```
[DISCONNECTED]
    ↓ (クライアント接続)
[CONNECTED]
    ↓ (コントローラー切断)
[RECONNECTING] ← 6秒のタイムアウト待機
    ↓ (再接続成功)        ↓ (タイムアウト)
[CONNECTED]          [CONNECTION_LOST_PERMANENTLY]
                            ↓
                     [EMERGENCY_STOP]
```

## 🐛 通信途絶時の処理改善

### 改善点1: ハートビート機構の強化

**変更箇所:** `WebSocketManager::checkHeartbeat()`

```cpp
void WebSocketManager::checkHeartbeat() {
    for (uint8_t num = 0; num < WEBSOCKETS_SERVER_CLIENT_MAX; ++num) {
        // Check if client slot is actually in use
        if (websocketsServer_.remoteIP(num) == (uint32_t)0) {
            last_pong_times_[num] = 0; // Reset unused slot
            continue;
        }

        // Initialize tracking for new connections
        if (last_pong_times_[num] == 0) {
            last_pong_times_[num] = current_time;
            sendPingToClient(num);
            Serial.printf("[WSS] New client #%u detected\n", num);
            continue;
        }

        unsigned long time_since_pong = current_time - last_pong_times_[num];
        
        if (time_since_pong > (PING_INTERVAL_MS + PONG_TIMEOUT_MS)) {
            Serial.printf("[WSS] Client #%u heartbeat timeout (%lu ms)\n", 
                         num, time_since_pong);
            websocketsServer_.disconnect(num);
        } else {
            sendPingToClient(num);
        }
    }
}
```

**改善内容:**
- ✅ 未使用スロットの明示的な検出とリセット
- ✅ 新規接続の初期化タイミングを明確化
- ✅ タイムアウト検出の信頼性向上

### 改善点2: 再接続タイムアウトのロジック改善

**変更箇所:** `WebSocketManager::loop()`

```cpp
if (connection_status_ == ConnectionStatus::RECONNECTING) {
    unsigned long current_time = millis();
    unsigned long total_elapsed = current_time - last_reconnection_time_;
    
    // Check every 2 seconds: 2s, 4s, 6s
    unsigned long next_check_time = RECONNECT_INTERVAL_MS * (reconnection_attempts_ + 1);
    
    if (total_elapsed >= next_check_time) {
        reconnection_attempts_++;

        if (reconnection_attempts_ >= MAX_RECONNECT_ATTEMPTS) {
            Serial.println("[WSS] ===== EMERGENCY STOP TRIGGERED =====");
            connection_status_ = ConnectionStatus::CONNECTION_LOST_PERMANENTLY;
            motorController_.emergencyStop();
            controller_active_ = false;
            controller_num_ = NO_CONTROLLER;
        }
    }
}
```

**改善内容:**
- ✅ 累積経過時間での判定（より確実）
- ✅ チェックポイントの明確化（2秒、4秒、6秒）
- ✅ 詳細なログ出力

### 改善点3: 詳細なログ出力

**変更箇所:** `WebSocketManager::handleClientDisconnected()`

```cpp
void WebSocketManager::handleClientDisconnected(uint8_t num) {
    Serial.printf("[WSS] ===== CLIENT DISCONNECTED =====\n");
    Serial.printf("[WSS] Client #%u disconnected\n", num);
    Serial.printf("[WSS] Disconnect analysis:\n");
    Serial.printf("[WSS]   - controller_active: %d\n", controller_active_);
    Serial.printf("[WSS]   - controller_num: %d\n", controller_num_);
    Serial.printf("[WSS]   - was_controller: %d\n", was_controller);
    
    if (was_controller) {
        Serial.println("[WSS] >>> CONTROLLER DISCONNECTED <<<");
        Serial.printf("[WSS] Reconnection timer started at: %lu ms\n", 
                     last_reconnection_time_);
        Serial.printf("[WSS] Timeout will occur at: %lu ms (6 seconds)\n", 
                     last_reconnection_time_ + (RECONNECT_INTERVAL_MS * MAX_RECONNECT_ATTEMPTS));
    }
}
```

**改善内容:**
- ✅ 構造化されたログ出力
- ✅ タイムスタンプの明示
- ✅ タイムアウト予定時刻の表示

## 📊 テストポイント

### 実機テストでの確認事項

#### 1. 通信途絶検出

**テスト手順:**
1. コントローラーを接続して操作開始
2. ネットワークを強制切断（WiFi OFF）
3. シリアルモニタを確認

**期待されるログ:**
```
[WSS] ===== CLIENT TIMEOUT DETECTED =====
[WSS] Client #0 heartbeat timeout (7000 ms). Force disconnecting.
[WSS] ===== CLIENT DISCONNECTED =====
[WSS] >>> CONTROLLER DISCONNECTED <<<
[WSS] Reconnection timer started at: 123456 ms
```

#### 2. 再接続タイムアウト

**テスト手順:**
1. 上記の通信途絶状態を維持
2. 6秒間待機
3. シリアルモニタとLEDを確認

**期待される動作:**
- 2秒後: `[WSS] Reconnection check 1/3`
- 4秒後: `[WSS] Reconnection check 2/3`
- 6秒後: `[WSS] ===== EMERGENCY STOP TRIGGERED =====`
- LED: 赤LED点灯、白LED（通信）点滅

#### 3. 状態整合性検証

**テスト手順:**
各状態遷移時にシリアルモニタを確認

**期待されるログ:**
```
[LED] WARNING: Invalid system state detected!
SystemState: Conn=RECON Motor=RUN Cal=Y Ctrl=Y
```

（不整合がある場合のみ表示）

## 🚀 今後の拡張

### Phase 1: 完全移行（推奨）

各クラスで`SystemState`を直接使用:

```cpp
class WebSocketManager {
private:
    SystemState system_state_;  // 統合状態
public:
    const SystemState& getSystemState() const { return system_state_; }
};
```

```cpp
// main.cpp
void loop() {
    SystemState state = webSocketManager.getSystemState();
    state.motor_state = motorController.getMotorState();
    state.is_calibrating = motorController.isCalibrating();
    // ...
    statusIndicator.update(state);
}
```

### Phase 2: 中央状態マネージャー（オプション）

```cpp
class SystemStateManager {
private:
    SystemState state_;
    MotorController& motor_;
    WebSocketManager& websocket_;
    
public:
    void update() {
        state_.motor_state = motor_.getMotorState();
        state_.connection_status = websocket_.getConnectionStatus();
        // ... 自動更新
    }
    
    const SystemState& getState() const { return state_; }
};
```

## 📝 まとめ

### 導入効果

| 指標 | Before | After |
|------|--------|-------|
| 状態管理の複雑度 | ⭐⭐⭐⭐⭐ | ⭐⭐ |
| パラメータ数（StatusIndicator） | 6個 | 1個 |
| デバッグの容易性 | ⭐⭐ | ⭐⭐⭐⭐⭐ |
| テストの容易性 | ⭐⭐ | ⭐⭐⭐⭐⭐ |

### 推奨事項

1. **即座に実施**: ハートビート機構の改善（Phase 1完了）
2. **次回実装**: SystemStateへの完全移行（Phase 2）
3. **将来的検討**: 中央状態マネージャー（Phase 3）

---

**最終更新:** 2025年10月4日  
**バージョン:** 1.0
