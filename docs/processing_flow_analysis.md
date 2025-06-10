# Web操作からモータ回転までの処理フロー分析

## 現在の処理フロー

### 1. フロントエンド (JavaScript)
```
User Input → Joystick Event → calculateJoystickValues() → sendControlCommand()
    ↓
座標計算:
- マウス/タッチ座標取得
- ジョイスティック中心からの相対座標計算
- maxDisplacement制約適用
- 角度・距離計算
    ↓
送信制御:
- sendInterval (50ms) による送信頻度制限
- HTTP POST /control エンドポイントへJSONデータ送信
- データ形式: {action: "joystick", x, y, angle, max_d}
```

### 2. バックエンド (WebServerManager)
```
HTTP Request → handleControl() → JSON解析 → アクション分岐
    ↓
入力検証:
- JSONフォーマット検証
- actionフィールド存在確認
- キャリブレーション状態確認
    ↓
joystickアクション処理:
- x, yフィールド存在確認
- motorController_.drive(x, y, max_d) 呼び出し
- レスポンスJSON生成
```

### 3. モータコントローラ (MotorController)
```
drive(x, y, max_d) → 座標正規化 → パワー計算 → パルス信号生成
    ↓
安全性チェック:
- キャリブレーション状態確認
- can_run_motors_フラグ確認
- パルス信号開始状態確認
    ↓
座標変換・パワー計算:
- 正規化: norm_x = x/max_d, norm_y = y/max_d
- forward_power = -norm_y (Y軸反転)
- turn_power = norm_x
- left_power = forward_power - turn_power
- right_power = forward_power + turn_power
    ↓
パルス信号生成:
- パワー値をPWMパルス幅(1100-1940μs)にマッピング
- 前進/後進方向に応じて通常信号/反転信号を設定
- targetPulse値設定
    ↓
スムージング処理 (update()メソッド):
- PULSE_SMOOTHING_STEP = 3μs/cycleで段階的変更
- currentPulse → targetPulseへ徐々に変更
- Servo.writeMicroseconds()でESCへ信号送信
```

## 現在の問題点と改善が必要な箇所

### 1. 座標取得タイミングの問題
- 現在: 50ms間隔での固定送信
- 問題: ユーザの操作感覚と送信タイミングのミスマッチ

### 2. 堅牢性の課題
- ネットワークエラー時の復旧処理不足
- 座標計算時の境界値エラー処理不備
- ジョイスティック状態の同期ずれ

### 3. パフォーマンスの課題
- 不要なHTTPリクエスト送信
- 座標計算の重複処理
