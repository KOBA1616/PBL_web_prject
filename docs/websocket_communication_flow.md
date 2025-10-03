# WebSocket通信フローと通信途絶処理

## 通信開始から終了までのタイミング

### 1. 起動時（初期化）
```
マイコン起動
  ↓
setup() 実行
  ↓
webSocketManager.begin() → WebSocketサーバー起動（ポート81）
  ↓
初期状態: connection_status_ = DISCONNECTED
```

### 2. クライアント接続
```
ブラウザでWebUI開く
  ↓
WebSocket接続要求
  ↓
handleClientConnected() 実行
  ↓
connection_status_ = CONNECTED
  ↓
クライアントに現在の状態をブロードキャスト
```

### 3. 通常通信中
```
クライアント → サーバー:
- ジョイスティック座標 {"action": "joystick", "x": 50, "y": 30, ...}
- STARTコマンド {"action": "start"}
- STOPコマンド {"action": "stop"}
- PONGレスポンス {"action": "pong"}

サーバー → クライアント:
- システム状態 {"status": "操作中", "motor_state": 1, ...}
- PINGリクエスト {"action": "ping"}

ハートビート:
- 5秒ごとにPINGをブロードキャスト
- クライアントがPONGで応答
- last_pong_times_[num]を更新
```

### 4. 通信途絶の検出と処理

#### Phase 1: コントローラー切断検出
```
コントローラー切断（WiFi途絶、タブ閉じる等）
  ↓
handleClientDisconnected() 実行
  ↓
was_controller == true?
  ↓ YES
connection_status_ = RECONNECTING
reconnection_attempts_ = 0
last_reconnection_time_ = millis()
motorController_.setMotorState(REDUCED_POWER) // 30%出力に減少
  ↓
ブロードキャスト: "コントローラーとの接続が切れました"
  ↓
return（早期終了で状態保護）
```

#### Phase 2: 再接続試行
```
loop() 内で2秒ごとに実行:
  ↓
if (connection_status_ == RECONNECTING)
  ↓
elapsed = current_time - last_reconnection_time_
  ↓
if (elapsed > 2000ms)
  ↓
reconnection_attempts_++
  ↓
reconnection_attempts_ >= 3?
  ↓ NO（1回目、2回目）
ログ出力: "再接続を試みています (1/3)" "再接続を試みています (2/3)"
```

#### Phase 3: 緊急停止トリガー（6秒後）
```
reconnection_attempts_ >= 3（3回目、6秒経過）
  ↓
connection_status_ = CONNECTION_LOST_PERMANENTLY
  ↓
motorController_.emergencyStop()
  ↓
motor_state_ = EMERGENCY_STOP
  ↓
モーター減衰停止（1秒かけて停止）
  ↓
controller_active_ = false
controller_num_ = NO_CONTROLLER
  ↓
ログ: "Reconnection failed after 3 attempts (6 sec). Triggering E-STOP."
```

### 5. 再接続後の復帰
```
新しいクライアントが接続
  ↓
handleClientConnected() 実行
  ↓
if (connection_status_ == RECONNECTING)
  ↓
clearEmergencyStop() 自動実行
motor_state_ = STOPPED
  ↓
connection_status_ = CONNECTED
  ↓
ブロードキャスト: "再接続しました。操作を再開してください。"
```

または

```
if (connection_status_ == CONNECTION_LOST_PERMANENTLY)
  ↓
clearEmergencyStop() 自動実行
motor_state_ = STOPPED
  ↓
connection_status_ = CONNECTED
  ↓
ブロードキャスト: "緊急停止を解除しました。STARTを押して操作を再開してください。"
```

## 状態遷移図

```
[DISCONNECTED] ──接続──> [CONNECTED]
                            │
                   コントローラー切断
                            │
                            ↓
                      [RECONNECTING]
                       /          \
                2秒以内         6秒経過
                再接続          （3回失敗）
                   /               \
                  ↓                 ↓
            [CONNECTED]    [CONNECTION_LOST_PERMANENTLY]
                                     │
                              emergencyStop()
                                     │
                                motor_state = EMERGENCY_STOP
```

## LED状態の連携

| 接続状態 | モーター状態 | 赤LED | 白LED（通信） | 白LED（モーター） |
|---------|------------|-------|--------------|----------------|
| DISCONNECTED | - | 消灯 | 点滅 | 消灯/点滅 |
| CONNECTED | RUNNING | 消灯 | 点灯 | 点灯 |
| CONNECTED | STOPPED | 消灯 | 点灯 | 点滅 |
| RECONNECTING | REDUCED_POWER | 消灯 | 高速点滅 | 点滅 |
| CONNECTION_LOST_PERMANENTLY | EMERGENCY_STOP | **点灯** | 点滅 | 消灯 |

## 競合防止メカニズム

### 1. 早期return
```cpp
if (was_controller) {
    connection_status_ = RECONNECTING;
    // ... 処理 ...
    return; // ← 重要: 状態上書きを防ぐ
}
```

### 2. 状態チェックの優先順位
```cpp
// handleClientDisconnected() 内
if (!is_any_client_connected && connection_status_ != ConnectionStatus::RECONNECTING) {
    // RECONNECTING状態は保護される
    connection_status_ = ConnectionStatus::DISCONNECTED;
}
```

### 3. タイムスタンプ管理
```cpp
last_reconnection_time_ = millis(); // タイマー開始
// 2秒間隔で再試行判定
if (elapsed > RECONNECT_INTERVAL_MS) { ... }
```

## 要件適合性チェック

### ✅ 実装済み要件

1. **通信途絶検出**: ハートビート（5秒）+ 再接続タイムアウト（6秒）
2. **再接続試行**: 2秒間隔で3回試行
3. **緊急停止**: 6秒後に自動的にemergencyStop()実行
4. **LED表示**: 
   - RECONNECTING時: 通信LED高速点滅
   - EMERGENCY_STOP時: 赤LED点灯
5. **状態保護**: 早期returnで競合防止
6. **自動復帰**: 再接続時に自動的にclearEmergencyStop()

### ✅ 競合なし

- RECONNECTING状態は他の状態遷移から保護される
- controller切断時のreturnで状態上書きを防止
- タイムスタンプベースの判定で確実な6秒カウント

## デバッグログ例

### 正常な再接続
```
[WSS] Client #0 disconnected.
[WSS] Controller has disconnected. Starting reconnection timeout.
[WSS] State set to RECONNECTING. Timer started at 12345
[WSS] Reconnection attempt 1/3 (elapsed: 2100 ms)
[WSS] Client #0 connected from 192.168.42.100
[WSS] Reconnection successful. Controller reconnected within timeout.
```

### 緊急停止トリガー
```
[WSS] Client #0 disconnected.
[WSS] Controller has disconnected. Starting reconnection timeout.
[WSS] Reconnection attempt 1/3 (elapsed: 2050 ms)
[WSS] Reconnection attempt 2/3 (elapsed: 4100 ms)
[WSS] Reconnection attempt 3/3 (elapsed: 6150 ms)
[WSS] Reconnection failed after 3 attempts (6 sec). Triggering E-STOP.
[WSS] Connection status set to: 2 (CONNECTION_LOST_PERMANENTLY)
[MOTOR] Emergency stop triggered! Starting decay...
[MOTOR] State changing: RUNNING (1) -> EMERGENCY_STOP (3)
[WSS] Motor state after emergencyStop(): 3 (should be 3 for EMERGENCY_STOP)
```
