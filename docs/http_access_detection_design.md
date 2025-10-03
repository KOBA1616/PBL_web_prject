# HTTP接続検知による通信LED点灯 - 設計レポート
**設計日時:** 2025年10月3日  
**要求:** Webサイトにアクセスした時点で通信LEDを点灯

---

## 🎯 要求分析

### 現在の動作
- **WebSocket接続時点**で通信LED点灯
- ページを開いてもWebSocketが接続するまでLEDは点滅のまま

### 要求される動作
- **HTTPアクセス時点**（ページを開いた瞬間）で通信LED点灯
- より早いタイミングでのLED点灯

---

## 🔧 実装方針

### 方針1: WebServerManagerに接続フラグを追加

```cpp
class WebServerManager {
private:
    bool http_accessed_ = false;  // HTTPアクセスフラグ

public:
    bool hasHttpAccess() const { return http_accessed_; }
};
```

**メリット:**
- シンプルな実装
- 既存コードへの影響最小

**デメリット:**
- 一度アクセスしたら永続的にtrue
- 再起動しないとリセットされない

---

### 方針2: StatusIndicatorのロジック修正（採用）

**現在のロジック:**
```cpp
case ConnectionStatus::DISCONNECTED:
    motor_led = false;
    comm_led = blink_state_;  // 点滅
    break;
```

**修正後のロジック:**
```cpp
case ConnectionStatus::DISCONNECTED:
    motor_led = false;
    // HTTP accessed OR WebSocket connected
    if (webServerManager.hasHttpAccess()) {
        comm_led = true;  // 点灯
    } else {
        comm_led = blink_state_;  // 点滅
    }
    break;
```

---

## 📐 実装設計

### 変更1: WebServerManager.h

```cpp
class WebServerManager {
public:
    WebServerManager(MotorController& motorController);
    void begin();
    void handleClient();
    bool hasHttpAccess() const;  // 新規追加

private:
    WebServer server_;
    WebContentManager webContentManager_;
    MotorController& motorController_;
    bool http_accessed_;  // 新規追加

    void setupRoutes();
    void handleRoot();
    void handleNotFound();
    void handleControl();
};
```

### 変更2: WebServerManager.cpp

```cpp
WebServerManager::WebServerManager(MotorController& motorController) 
    : server_(80), motorController_(motorController), http_accessed_(false) {
}

bool WebServerManager::hasHttpAccess() const {
    return http_accessed_;
}

void WebServerManager::handleRoot() {
    http_accessed_ = true;  // HTTPアクセスを記録
    String html = webContentManager_.getCompleteHTML();
    server_.send(200, "text/html; charset=utf-8", html);
}
```

### 変更3: StatusIndicator.h

```cpp
class StatusIndicator {
public:
    StatusIndicator();
    void begin();
    void update(ConnectionStatus conn_status, MotorState motor_state, 
                bool is_calibrating, bool http_accessed);  // 引数追加
    // ...
};
```

### 変更4: StatusIndicator.cpp

```cpp
void StatusIndicator::update(ConnectionStatus conn_status, MotorState motor_state, 
                              bool is_calibrating, bool http_accessed) {
    // ... 既存のコード ...

    switch (conn_status) {
        case ConnectionStatus::DISCONNECTED:
            motor_led = false;
            // HTTPアクセスがあれば点灯、なければ点滅
            comm_led = http_accessed ? true : blink_state_;
            break;
        // ... 他は変更なし ...
    }
}
```

### 変更5: main.cpp

```cpp
void loop() {
    webServerManager.handleClient();
    webSocketManager.loop();
    checkEmergencyStop();
    motorController.update();

    // HTTP接続状態も渡す
    statusIndicator.update(
        webSocketManager.getConnectionStatus(),
        motorController.getMotorState(),
        motorController.isCalibrating(),
        webServerManager.hasHttpAccess()  // 追加
    );
}
```

---

## 📊 LED動作仕様（修正後）

| 状態 | 緊急LED | モーターLED | 通信LED |
|-----|:---:|:---:|:---:|
| **電源投入時** | ⚫ OFF | ⚫ OFF | ⚫ OFF |
| **WiFi起動後（HTTP未接続）** | ⚫ OFF | ⚫ OFF | 🟡 点滅(500ms) |
| **Webサイトアクセス（HTTPアクセス）** | ⚫ OFF | ⚫ OFF | 🟢 **点灯** ✅ |
| **WebSocket接続完了** | ⚫ OFF | 🟡 点滅(500ms) | 🟢 点灯 |
| **キャリブレーション中** | ⚫ OFF | 🟡 速い点滅(150ms) | 🟢 点灯 |
| **運転中** | ⚫ OFF | 🟢 点灯 | 🟢 点灯 |

**変更点:**
- Webサイトにアクセスした瞬間に通信LEDが点灯 ✅
- WebSocket接続を待たずに点灯

---

## 🧪 動作シーケンス

### シーケンス1: 初回アクセス

```
1. マイコン電源投入
   → 緊急LED: OFF, モーターLED: OFF, 通信LED: OFF

2. WiFi AP起動
   → 緊急LED: OFF, モーターLED: OFF, 通信LED: 点滅(500ms)

3. スマホでブラウザを開き、192.168.42.1 にアクセス
   → handleRoot() が呼ばれる
   → http_accessed_ = true
   → 緊急LED: OFF, モーターLED: OFF, 通信LED: 点灯 ✅

4. ページ読み込み完了（WebSocket接続）
   → 緊急LED: OFF, モーターLED: 点滅(500ms), 通信LED: 点灯
```

### シーケンス2: ページリロード

```
1. ページリロード（F5押下）
   → handleRoot() が再度呼ばれる
   → http_accessed_ は既に true
   → 通信LED: 点灯のまま（変化なし）
```

---

## ⚠️ 注意事項

### 注意1: http_accessed_フラグの永続性

**問題:**
- 一度Webアクセスすると、http_accessed_は永続的にtrue
- マイコン再起動しない限りリセットされない

**影響:**
- WebSocket切断後も通信LEDが点灯したまま
- ただし、WebSocket切断時は`CONNECTION_LOST_PERMANENTLY`状態になり、緊急停止LEDが点灯するため、通信LEDの状態は無関係

**結論:** 実用上問題なし ✅

### 注意2: WebSocketとHTTPの関係

**現在の状態管理:**
- WebSocket接続状態: `ConnectionStatus`（DISCONNECTED/CONNECTED/RECONNECTING/CONNECTION_LOST_PERMANENTLY）
- HTTP接続状態: `http_accessed_`（bool）

**優先順位:**
1. WebSocket CONNECTED → モーターLED点滅、通信LED点灯
2. WebSocket DISCONNECTED + HTTP accessed → 通信LED点灯
3. WebSocket DISCONNECTED + HTTP not accessed → 通信LED点滅

---

## ✅ 実装チェックリスト

- [ ] WebServerManager.h に`http_accessed_`と`hasHttpAccess()`追加
- [ ] WebServerManager.cpp のコンストラクタで`http_accessed_`初期化
- [ ] WebServerManager.cpp の`handleRoot()`で`http_accessed_ = true`設定
- [ ] WebServerManager.cpp に`hasHttpAccess()`実装
- [ ] StatusIndicator.h の`update()`に`http_accessed`引数追加
- [ ] StatusIndicator.cpp の`update()`実装を修正
- [ ] main.cpp の`loop()`で`hasHttpAccess()`を渡す

---

## 📈 影響範囲

### 変更ファイル
1. `include/WebServerManager.h` - メンバー変数とメソッド追加
2. `src/WebServerManager.cpp` - フラグ設定とアクセサ実装
3. `include/StatusIndicator.h` - update()シグネチャ変更
4. `src/StatusIndicator.cpp` - LED制御ロジック修正
5. `src/main.cpp` - update()呼び出し引数追加

### 変更行数
- 合計約10行の追加/変更

---

## 🎉 期待される効果

### ユーザー体験の向上
- ✅ Webページを開いた瞬間に通信LEDが点灯
- ✅ 接続確認がより直感的
- ✅ WebSocket接続を待たずにフィードバック

### 技術的メリット
- ✅ HTTPとWebSocketの接続状態を独立管理
- ✅ 既存コードへの影響最小
- ✅ シンプルで保守しやすい実装

**実装を開始します！**
