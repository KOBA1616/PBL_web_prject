# ジョイスティック通信機能 - 段階的デバッグガイド

## 🔍 概要

WebブラウザからPico Wへのジョイスティックデータ送信機能を段階的にテストし、エラーを特定するためのデバッグ手順書です。

## 📁 作成されたファイル

### 1. スタンドアロンテストファイル
- `debug_minimal.html` - ブラウザで直接開けるテストページ
- `src/html_content_minimal.cpp` - Pico W用最小限実装

### 2. デバッグ段階

#### 段階1: 基本座標計算のみ
```javascript
// 有効化される機能
- ジョイスティック座標系初期化
- クリック位置の座標計算
- 正規化座標の計算
- 視覚的フィードバック

// 無効化される機能  
- サーバー通信
- モーター制御
```

#### 段階2: 通信機能追加
```javascript
// 追加される機能
- fetch() によるHTTP POST送信
- JSON形式でのデータ送信
- エラーハンドリング
- 応答データの解析

// まだ無効
- 複雑なジョイスティックデータ
- 高頻度送信
```

#### 段階3: 完全なモーター制御
```javascript
// 追加される機能
- 角度データの送信
- 正規化座標の送信
- モーター較正状態の確認
- フルジョイスティック制御
```

## 🚀 テスト手順

### ステップ1: スタンドアロンテスト

1. **ブラウザでテスト**
   ```bash
   # debug_minimal.htmlをブラウザで開く
   start debug_minimal.html
   ```

2. **段階1テスト**
   - "段階1: 基本座標計算" ボタンをクリック
   - ジョイスティックをクリックして座標計算を確認
   - デバッグログで座標が正しく計算されることを確認

3. **問題がある場合**
   - ブラウザ開発者ツール (F12) でエラーログ確認
   - ジョイスティック要素のサイズが0でないか確認

### ステップ2: Pico W実機テスト

1. **元ファイルをバックアップ**
   ```bash
   cp src/html_content.cpp src/html_content_backup.cpp
   ```

2. **最小限実装に切り替え**
   ```bash
   cp src/html_content_minimal.cpp src/html_content.cpp
   ```

3. **コンパイル & アップロード**
   ```bash
   pio run --target upload
   ```

4. **接続テスト**
   - WiFi "PBL_server" に接続
   - http://192.168.4.1 にアクセス
   - "サーバー接続テスト" ボタンをクリック

### ステップ3: 段階的機能有効化

#### 段階A: 基本通信確認
```javascript
// sendCommand関数のテスト
document.getElementById('ping-btn').click(); // ping送信
document.getElementById('start-btn').click(); // start送信  
document.getElementById('stop-btn').click();  // stop送信
```

#### 段階B: ジョイスティック座標送信
```javascript
// 最小限ジョイスティックデータ
const minimalData = {
    x: 25.5,
    y: -30.2,
    max_d: 75.0
};
```

#### 段階C: 完全なジョイスティックデータ
```javascript
// コメントアウトを外して段階的に追加
const fullData = {
    x: 25.5,
    y: -30.2,
    max_d: 75.0,
    angle: 310,                    // 追加1
    normalized_x: 0.340,          // 追加2
    normalized_y: -0.403          // 追加3
};
```

## 🔧 デバッグポイント

### フロントエンド確認項目

1. **座標計算**
   ```javascript
   // ブラウザコンソールで確認
   console.log('joystickCenterX:', joystickCenterX);
   console.log('joystickCenterY:', joystickCenterY); 
   console.log('maxDisplacement:', maxDisplacement);
   ```

2. **JSON送信データ**
   ```javascript
   // 送信前にデータを確認
   console.log('送信データ:', JSON.stringify(payload));
   ```

3. **HTTP応答**
   ```javascript
   // fetch応答を確認
   response.text().then(text => console.log('応答:', text));
   ```

### バックエンド確認項目

1. **シリアルモニター**
   ```bash
   pio device monitor
   ```

2. **受信データ確認**
   ```cpp
   // WebServerManager.cpp内で確認
   logger_.debugf("Received JSON: %s", body.c_str());
   ```

3. **MotorController呼び出し**
   ```cpp
   // drive関数の引数確認
   logger_.debugf("Joystick: x=%.2f, y=%.2f, radius=%.2f", 
                  joystick_x, joystick_y, joystick_radius);
   ```

## 🐛 よくある問題と解決方法

### 問題1: ジョイスティック座標が0になる
```javascript
// 原因: DOM要素のサイズ取得失敗
// 解決: 初期化タイミングを調整
setTimeout(() => {
    initJoystickGeometry();
}, 100);
```

### 問題2: サーバー接続失敗
```bash
# 原因: WiFi接続またはファームウェア問題
# 解決: 段階的確認
1. ping 192.168.4.1        # IP到達性確認
2. telnet 192.168.4.1 80   # ポート確認
3. シリアルモニターでエラー確認
```

### 問題3: JSON解析エラー
```cpp
// 原因: 不正なJSON形式
// 解決: 送信データを簡素化
{
    "action": "joystick",
    "x": 10,
    "y": 20
}
```

### 問題4: モーター応答なし
```cpp
// 原因: 較正未完了またはcan_run_motors_=false
// 解決: 状態確認
logger_.debugf("Calibrated: %s, CanRun: %s", 
               isCalibrated() ? "Yes" : "No",
               canRunMotors() ? "Yes" : "No");
```

## 📈 段階的復元手順

### 元の機能を徐々に追加
1. **基本送信確認後**
   ```javascript
   // angle データを追加
   angle: Math.round(result.angle)
   ```

2. **角度送信確認後**
   ```javascript
   // 正規化座標を追加
   normalized_x: result.normalizedX,
   normalized_y: result.normalizedY
   ```

3. **データ送信確認後**
   ```javascript
   // 送信頻度制御を追加
   const sendInterval = 50; // ms
   let lastSentTime = 0;
   ```

4. **頻度制御確認後**
   ```javascript
   // ドラッグ操作を追加
   joystickHandle.addEventListener('mousedown', onDragStart);
   ```

## 🔄 復元完了後

```bash
# 元のファイルに戻す場合
cp src/html_content_backup.cpp src/html_content.cpp
pio run --target upload
```

この段階的アプローチにより、ジョイスティック機能の問題箇所を特定し、確実に動作する最小構成から段階的に機能を追加できます。
