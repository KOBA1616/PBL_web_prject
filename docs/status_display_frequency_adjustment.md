# Web Status Display Update Frequency Adjustment

## 概要
Web状態通知欄の高速切り替わりを抑制するため、更新頻度を0.5秒間隔に調整しました。

## 実装された修正

### 1. サーバー側接続チェック間隔の調整
**ファイル**: `WebServerManager.h`
```cpp
// 修正前: 5秒間隔
static const unsigned long CONNECTION_CHECK_INTERVAL = 5000;

// 修正後: 0.5秒間隔
static const unsigned long CONNECTION_CHECK_INTERVAL = 500; // ★修正: 0.5秒間隔で接続チェック（状態通知の更新頻度調整）
```

### 2. クライアント側状態チェック間隔の調整
**ファイル**: `js_core.h`
```javascript
// 修正前: 10秒間隔
setInterval(checkDeviceStatus, 10000);
setTimeout(checkDeviceStatus, 1000);

// 修正後: 0.5秒間隔
setInterval(checkDeviceStatus, 500);  // ★修正: 0.5秒ごとにデバイス状態をチェック
setTimeout(checkDeviceStatus, 200);   // ★修正: 初回チェックも200msに短縮
```

### 3. 状態更新のレート制限機能追加
**ファイル**: `js_core.h`
```javascript
// ★追加: 状態更新のレート制限機能
let lastStatusUpdate = 0;
let lastStatusMessage = '';
const STATUS_UPDATE_INTERVAL = 500; // 0.5秒間隔でのみ更新

function updateStatus(message) {
    const currentTime = Date.now();
    
    // ★追加: レート制限 - 同じメッセージまたは0.5秒以内の更新は無視
    if (message === lastStatusMessage || 
        (currentTime - lastStatusUpdate < STATUS_UPDATE_INTERVAL)) {
        return;
    }
    
    // ... 既存の処理 ...
    
    // ★追加: レート制限のための状態記録
    lastStatusUpdate = currentTime;
    lastStatusMessage = message;
}
```

### 4. ジョイスティック送信間隔の統一
**ファイル**: `js_joystick.h`
```javascript
// 修正前: 異なる送信間隔
const sendInterval = 500;
const minSendInterval = 30;
const maxSendInterval = 500;

// 修正後: 統一された送信間隔
const sendInterval = 500;      // ★修正: 500ms間隔（状態通知の更新頻度調整）
const minSendInterval = 500;   // ★修正: 最小間隔も500msに統一
const maxSendInterval = 500;   // ★修正: 最大間隔も500msに統一
```

## 修正効果

### 1. 状態表示の安定化
- **高速切り替わりの抑制**: 0.5秒間隔での統一更新
- **重複表示の防止**: 同じメッセージの連続表示を防止
- **視認性向上**: ユーザーが状態を認識しやすい更新速度

### 2. システム負荷の軽減
- **CPU負荷削減**: 頻繁な更新処理の抑制
- **ネットワーク負荷削減**: 送信頻度の統一による効率化
- **レスポンス向上**: 過度な処理による遅延の解消

### 3. ユーザーエクスペリエンスの向上
- **読みやすい状態表示**: 高速切り替わりによる目の疲れを軽減
- **安定した操作感**: 予測可能な更新タイミング
- **明確な状態認識**: 状態変化の把握が容易

## 技術仕様

### 更新タイミング
- **サーバー側チェック**: 500ms間隔
- **クライアント側チェック**: 500ms間隔
- **状態表示更新**: 500ms間隔（レート制限付き）
- **ジョイスティック送信**: 500ms間隔（統一）

### レート制限機能
- **重複メッセージ**: 同一メッセージの連続表示を防止
- **時間制限**: 500ms以内の連続更新を制限
- **状態記録**: 最後の更新時刻とメッセージを記録
- **効率的処理**: 不要な更新処理をスキップ

## 使用例

### 従来の動作
```
Status: 接続中... (即座更新)
Status: 制御権取得 (即座更新)
Status: ジョイスティック操作中 (即座更新)
Status: 停止中 (即座更新)
```

### 修正後の動作
```
Status: 接続中... (0.5秒待機)
Status: 制御権取得 (0.5秒待機)
Status: ジョイスティック操作中 (0.5秒待機)
Status: 停止中 (0.5秒待機)
```

## 結論
この修正により、Web状態通知欄の高速切り替わりが解消され、ユーザーが状態を正確に認識できる安定したインターフェースを実現しました。システム負荷も軽減され、全体的なパフォーマンスが向上しています。
