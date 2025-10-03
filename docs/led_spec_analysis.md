# LED仕様差異分析レポート
**分析日時:** 2025年10月3日  
**対象:** LED制御ロジックの仕様との差異

---

## 📋 要求仕様

| 状態 | 緊急LED | モーターLED | 通信LED |
|-----|--------|-----------|---------|
| **電源投入時** | OFF | OFF | OFF |
| **サーバー準備中** | OFF | OFF | **点滅** |
| **サーバー接続完了** | OFF | **点滅** | 点灯 |
| **1回目web_STARTボタン押下時** | OFF | **点灯** | 点灯 |
| **物理緊急ボタン押下時** | 点灯 | OFF | OFF |
| **通信途絶時** | 点灯 | OFF | **点滅** |
| **web_STOPボタン押下時** | OFF | **点滅** | 点灯 |
| **再開のためweb_STARTボタン押下時** | OFF | **点灯** | 点灯 |

---

## 🔍 現在の実装との差異

### 状態マッピング

| 状態 | ConnectionStatus | MotorState | キャリブ中 |
|-----|-----------------|-----------|-----------|
| **電源投入時** | DISCONNECTED | STOPPED | false |
| **サーバー準備中** | DISCONNECTED | STOPPED | false |
| **サーバー接続完了** | CONNECTED | STOPPED | false |
| **1回目web_STARTボタン押下時** | CONNECTED | RUNNING | true (キャリブ中) |
| **物理緊急ボタン押下時** | any | EMERGENCY_STOP | false |
| **通信途絶時** | CONNECTION_LOST_PERMANENTLY | EMERGENCY_STOP | false |
| **web_STOPボタン押下時** | CONNECTED | STOPPED | false |
| **再開のためweb_STARTボタン押下時** | CONNECTED | RUNNING | false |

---

## ❌ 現在の実装の問題点

### 問題1: サーバー接続完了時
**要求:** モーターLED = 点滅  
**現在:** モーターLED = 点滅 ✅  
**状態:** OK

### 問題2: 1回目web_STARTボタン押下時（キャリブレーション中）
**要求:** モーターLED = 点灯  
**現在:** モーターLED = **速い点滅（150ms）** ❌  
**問題:** キャリブレーション中は速い点滅になっている

### 問題3: 物理緊急ボタン押下時
**要求:** 通信LED = OFF  
**現在:** 通信LED = OFF ✅  
**状態:** OK

### 問題4: 通信途絶時
**要求:** 通信LED = 点滅  
**現在:** 通信LED = 点滅 ✅  
**状態:** OK

---

## 🔧 修正方針

### 修正1: キャリブレーション中のモーターLED
```cpp
// 現在の実装（間違い）
if (is_calibrating) {
    motor_led = fast_blink_state_;  // ❌ 速い点滅
    comm_led = true;
    emergency_led = false;
}

// 修正後（正しい）
if (is_calibrating) {
    motor_led = true;  // ✅ 点灯
    comm_led = true;
    emergency_led = false;
}
```

**理由:**
- 仕様書で「1回目web_STARTボタン押下時」= モーターLED点灯
- キャリブレーションはSTARTボタン押下直後の処理
- したがってキャリブレーション中は点灯すべき

---

## 📊 修正後の状態遷移表

### 詳細な状態遷移

| 状態 | conn_status | motor_state | is_calib | 緊急LED | モーターLED | 通信LED |
|-----|------------|------------|---------|--------|-----------|---------|
| **電源投入** | DISCONNECTED | STOPPED | false | OFF | OFF | OFF |
| **サーバー準備中** | DISCONNECTED | STOPPED | false | OFF | OFF | 点滅(500ms) |
| **接続完了** | CONNECTED | STOPPED | false | OFF | 点滅(500ms) | 点灯 |
| **1回目START押下** | CONNECTED | RUNNING | true | OFF | **点灯** ✅ | 点灯 |
| **キャリブ完了** | CONNECTED | RUNNING | false | OFF | 点灯 | 点灯 |
| **物理E-stop** | any | EMERGENCY_STOP | false | 点灯 | OFF | OFF |
| **通信途絶** | CONN_LOST_PERM | EMERGENCY_STOP | false | 点灯 | OFF | 点滅(500ms) |
| **web_STOP押下** | CONNECTED | STOPPED | false | OFF | 点滅(500ms) | 点灯 |
| **再START押下** | CONNECTED | RUNNING | false | OFF | 点灯 | 点灯 |

---

## ✅ 修正内容

### StatusIndicator.cpp の修正

**行39-43を以下に変更:**

```cpp
// Priority 1: Calibration in progress
if (is_calibrating) {
    motor_led = true;       // ✅ 点灯（修正: fast_blink_state_ → true）
    comm_led = true;
    emergency_led = false;
}
```

---

## 🧪 テストケース

### テスト1: 電源投入～接続まで

| ステップ | 状態 | 緊急LED | モーターLED | 通信LED |
|---------|-----|--------|-----------|---------|
| 1. 電源ON | 起動直後 | ⚫ OFF | ⚫ OFF | ⚫ OFF |
| 2. WiFi接続中 | サーバー準備 | ⚫ OFF | ⚫ OFF | 🟡 点滅 |
| 3. 接続成功 | 接続完了 | ⚫ OFF | 🟡 点滅 | 🟢 点灯 |

### テスト2: STARTボタン押下～運転

| ステップ | 状態 | 緊急LED | モーターLED | 通信LED |
|---------|-----|--------|-----------|---------|
| 4. STARTボタン押下 | キャリブ開始 | ⚫ OFF | 🟢 点灯 | 🟢 点灯 |
| 5. キャリブ完了 | 運転中 | ⚫ OFF | 🟢 点灯 | 🟢 点灯 |
| 6. ジョイスティック操作 | 運転中 | ⚫ OFF | 🟢 点灯 | 🟢 点灯 |

### テスト3: STOP～再START

| ステップ | 状態 | 緊急LED | モーターLED | 通信LED |
|---------|-----|--------|-----------|---------|
| 7. STOPボタン押下 | 停止 | ⚫ OFF | 🟡 点滅 | 🟢 点灯 |
| 8. STARTボタン押下 | 運転再開 | ⚫ OFF | 🟢 点灯 | 🟢 点灯 |

### テスト4: 緊急停止

| ステップ | 状態 | 緊急LED | モーターLED | 通信LED |
|---------|-----|--------|-----------|---------|
| 9. 物理E-stopボタン | 緊急停止 | 🔴 点灯 | ⚫ OFF | ⚫ OFF |
| 10. E-stop解除 | 停止状態 | ⚫ OFF | 🟡 点滅 | 🟢 点灯 |

### テスト5: 通信途絶

| ステップ | 状態 | 緊急LED | モーターLED | 通信LED |
|---------|-----|--------|-----------|---------|
| 11. 通信切断 | 通信喪失 | 🔴 点灯 | ⚫ OFF | 🟡 点滅 |
| 12. 再接続 | 接続回復 | ⚫ OFF | 🟡 点滅 | 🟢 点灯 |

---

## 📈 影響範囲

### 変更ファイル
- `src/StatusIndicator.cpp` - 1行のみ修正

### 変更内容
```cpp
// 行41
motor_led = fast_blink_state_;  // 変更前
motor_led = true;               // 変更後
```

### Flash使用量への影響
- 予想: ほぼ変化なし（1命令の置き換え）

---

## ✅ 結論

**修正箇所:** 1箇所のみ  
**修正内容:** キャリブレーション中のモーターLEDを速い点滅から点灯に変更

これで仕様書通りの動作になります！
