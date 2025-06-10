# ジョイスティック操作とモータ回転数の関係

## 座標系とモータ制御の対応

### 1. ジョイスティック座標系
```
     ↑ Y- (前進)
     |
←X-  +  X+→
     |
     ↓ Y+ (後進)

中心点 (0, 0) = 停止
最大変位: ±93.5 ピクセル (maxDisplacement)
```

### 2. 座標からパワー値への変換

#### 正規化処理
```cpp
norm_x = x_val / max_joystick_displacement;  // -1.0 ~ 1.0
norm_y = y_val / max_joystick_displacement;  // -1.0 ~ 1.0
```

#### パワー計算（改良版）
```cpp
// ジョイスティック座標系からモータ制御系への変換
forward_power = -norm_y;  // Y軸反転: 上(-Y)=前進(+), 下(+Y)=後進(-)
turn_power = norm_x;      // X軸: 左(-X)=左旋回(-), 右(+X)=右旋回(+)

// 差動ステアリング制御
left_power = forward_power - turn_power;   // 左モータパワー
right_power = forward_power + turn_power;  // 右モータパワー

// パワー値制限
left_power = constrain(left_power, -1.0, 1.0);
right_power = constrain(right_power, -1.0, 1.0);
```

#### 動作モード別制御
- **前進時 (power > 0)**: 正回転で速度調整
- **後進時 (power < 0)**: 反転信号ON + 正回転で速度調整
- **旋回時**: 左右モータの回転差で進路変更

### 3. パワー値からPWM信号への変換

#### PWM信号範囲
- **停止**: 1100μs
- **ニュートラル**: 1500μs  
- **最大前進**: 1940μs
- **後進制御**: 反転信号 ON(1940μs) + 通常信号で速度制御

#### マッピング計算
```cpp
// 前進の場合 (power > 0)
pulse = map(power * 100, 0, 100, 1500μs, 1940μs);
reverse_signal = 1100μs (OFF);

// 後進の場合 (power < 0) 
pulse = map((-power) * 100, 0, 100, 1500μs, 1940μs);
reverse_signal = 1940μs (ON);

// 停止の場合 (power = 0)
pulse = 1100μs;
reverse_signal = 1100μs (OFF);
```

## 具体的な操作例

### ケース1: 前進 (Y = -50, X = 0)
```
norm_y = -50/93.5 = -0.535
norm_x = 0/93.5 = 0

forward_power = -(-0.535) = 0.535
turn_power = 0

left_power = 0.535 - 0 = 0.535
right_power = 0.535 + 0 = 0.535

→ 両モータ前進、53.5%パワー
→ PWM: ~1650μs (両モータ)
```

### ケース2: 右旋回 (Y = 0, X = 40)
```
norm_y = 0/93.5 = 0
norm_x = 40/93.5 = 0.428

forward_power = 0
turn_power = 0.428

left_power = 0 - 0.428 = -0.428
right_power = 0 + 0.428 = 0.428

→ 左モータ後進42.8%、右モータ前進42.8%
→ 右旋回動作
```

### ケース3: 左前進 (Y = -60, X = -30)
```
norm_y = -60/93.5 = -0.642
norm_x = -30/93.5 = -0.321

forward_power = 0.642
turn_power = -0.321

left_power = 0.642 - (-0.321) = 0.963
right_power = 0.642 + (-0.321) = 0.321

→ 左モータ96.3%前進、右モータ32.1%前進
→ 左カーブしながら前進
```

## デバッグ出力の見方

### フロントエンド (ブラウザコンソール)
```javascript
// 座標計算確認
console.log(`Calculated: x=${x}, y=${y}, handleX=${handleX}, handleY=${handleY}`);

// 送信データ確認  
console.log(`Sending: x=${handleX}, y=${handleY}, angle=${angleDegrees}`);
```

### バックエンド (シリアルモニタ)
```cpp
// WebServerManager
[DEBUG] WebServer: Received joystick command: x=40.00, y=-60.00, max_d=93.50

// MotorController
[DEBUG] MotorController: Raw input x_val=40.00 y_val=-60.00 norm_x=0.43 norm_y=-0.64
[DEBUG] MotorController: forward_power=0.64 turn_power=0.43 left_power=0.21 right_power=1.07
```

## トラブルシューティング

### 座標が0になる場合
1. **ドラッグが検出されない**: イベントハンドラの登録確認
2. **座標計算エラー**: maxDisplacementの値確認
3. **DOM要素未準備**: DOMContentLoaded後の初期化確認

### モータが動かない場合
1. **キャリブレーション**: isCalibrated()がtrueか確認
2. **モータ許可フラグ**: can_run_motors_がtrueか確認  
3. **パルス信号開始**: pulse_signals_started_がtrueか確認

### 期待と違う動作の場合
1. **座標系確認**: norm_x, norm_yの符号確認
2. **パワー計算**: left_power, right_powerの値確認
3. **PWM信号**: 実際のパルス幅確認

## 最適化のポイント

### 応答性向上
- **デッドゾーン調整**: 0.03以下を無視
- **スムージング**: 3μs/cycleで段階的変化
- **タイムアウト**: 2秒でモータ停止

### 精度向上  
- **座標丸め**: Math.round()で整数化
- **境界値制限**: constrain()で範囲制限
- **ゼロ除算防止**: maxDisplacement最小値設定
