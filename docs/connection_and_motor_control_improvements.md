# 接続問題とモータ制御改善レポート

## 修正概要

"Waiting for connection"表示でジョイスティック操作ができない問題と、モータ回転制御ロジックの改善を実施しました。

## 主な問題点と解決策

### 1. 接続状態の問題
**問題**: Webページが"Waiting for connection"で停止し、操作不可能
**原因**: サーバー接続確認機能の不在
**解決策**: 
- サーバーとの接続テスト機能実装
- `ping`エンドポイント追加
- 自動再接続機能

### 2. システム初期化の改善
**問題**: ページ読み込み時にシステム状態が不明
**解決策**:
- DOM完全ロード後の自動接続テスト
- システム状態表示の改善
- キャリブレーション状態の可視化

### 3. モータ制御ロジックの明確化
**要求**: スティック位置に応じた差動制御の実装
**実装内容**:
- **上側移動（前進）**: 正回転で左右モータ速度差による進路制御
- **下側移動（後進）**: 反転信号 + 正回転による後進制御
- **左右旋回**: モータ回転数差による滑らかな方向転換

## 実装した機能

### 1. 接続診断システム

```javascript
function testServerConnection() {
    fetch('/control', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: 'ping' })
    })
    .then(response => response.json())
    .then(data => {
        if (data.calibrated) {
            updateStatus('Connected. System ready. ESCs calibrated.');
            // ジョイスティック有効化
        } else {
            updateStatus('Connected. Press Start to calibrate ESCs.');
            // キャリブレーション待機状態
        }
    })
    .catch(error => {
        updateStatus('Connection failed. Check WiFi connection to PBL_server.');
        // 3秒後に自動再試行
        setTimeout(testServerConnection, 3000);
    });
}
```

### 2. サーバー側ping応答

```cpp
// WebServerManager.cpp
else if (strcmp(action, "ping") == 0) {
    responseDoc["status"] = "Server online";
    responseDoc["calibrated"] = motorController_.isCalibrated();
    responseDoc["motors_enabled"] = motorController_.canRunMotors();
    logger_.debug("WebServer: Ping request received");
}
```

### 3. モータ制御ロジック（既存の改良）

#### 差動ステアリング制御
```cpp
// 座標からパワー値への変換
float forward_power = -norm_y;  // Y軸反転: 上=前進, 下=後進
float turn_power = norm_x;      // X軸: 左=左旋回, 右=右旋回

// 差動制御計算
float left_power = forward_power - turn_power;
float right_power = forward_power + turn_power;
```

#### PWM信号制御
- **前進時 (power > 0)**: 
  - 通常信号: 1500-1940μs（速度制御）
  - 反転信号: 1100μs（OFF）

- **後進時 (power < 0)**:
  - 通常信号: 1500-1940μs（速度制御）
  - 反転信号: 1940μs（ON - 逆回転有効）

- **停止時 (power = 0)**:
  - 通常信号: 1100μs（停止）
  - 反転信号: 1100μs（OFF）

## 操作例

### 前進直進（Y=-50, X=0）
```
forward_power = 0.535, turn_power = 0
→ 両モータ53.5%前進、PWM=1650μs
```

### 右旋回（Y=0, X=40）
```
left_power = -0.428, right_power = 0.428
→ 左モータ42.8%後進、右モータ42.8%前進
```

### 左前進（Y=-60, X=-30）
```
left_power = 0.963, right_power = 0.321  
→ 左96.3%前進、右32.1%前進（左カーブ）
```

## 追加したメソッド

### MotorController
```cpp
bool canRunMotors();  // モータ動作許可状態確認
```

### JavaScript
```javascript
testServerConnection();  // サーバー接続テスト
```

## 動作フロー

1. **ページロード**: DOM初期化完了後、サーバー接続テスト実行
2. **接続成功**: システム状態確認、UI状態更新
3. **キャリブレーション済み**: ジョイスティック有効化、操作可能
4. **未キャリブレーション**: Start Calibrationボタン有効化
5. **接続失敗**: エラー表示、3秒後自動再試行

## 期待される効果

1. **操作性向上**: 
   - 接続状態の明確化
   - システム準備完了の可視化
   - 自動再接続による安定性

2. **モータ制御精度**:
   - 滑らかな前進/後進制御
   - 左右差動による精密な旋回
   - 反転信号による確実な後進動作

3. **デバッグ効率**:
   - 接続問題の即座な検出
   - システム状態の詳細表示
   - 自動診断機能

## ファイル変更一覧

- `src/html_content.cpp`: 接続テスト機能追加
- `src/WebServerManager.cpp`: pingエンドポイント追加
- `include/MotorController.h`: canRunMotors()メソッド追加
- `src/MotorController.cpp`: canRunMotors()実装追加
- `docs/joystick_motor_mapping.md`: 制御仕様明確化

---

**修正完了日**: 2025年6月10日  
**対象システム**: Raspberry Pi Pico W モータ制御システム  
**修正範囲**: 接続診断、システム初期化、モータ制御ロジック
