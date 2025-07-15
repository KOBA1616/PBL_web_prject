// JavaScript Joystick Controller - ジョイスティック制御専用
#ifndef JS_JOYSTICK_H
#define JS_JOYSTICK_H

#include <Arduino.h>

const char js_joystick[] PROGMEM = R"JS(
        // === JOYSTICK CONTROLLER ===
          let isDragging = false;
        let joystickCenterX, joystickCenterY;
        let maxDisplacement = 0;
        let lastSentTime = 0;

        // ★追加: コマンド送信制御（スロットリング＆短時間操作フィルタ）
        const COMMAND_THROTTLE_INTERVAL = 100; // コマンド送信を100msに1回に制限
        const MIN_DRAG_DURATION = 200;         // 200ms未満の操作は、最後の停止コマンドのみ送信
        let dragStartTime = 0;

        const sendInterval = 500; // 500ms間隔に変更（低頻度送信）
        const minSendInterval = 30;
        const maxSendInterval = 500; // 最大値も500msに調整
        let consecutiveZeroCommands = 0;
        let isJoystickActive = false;
        let lastJoystickPosition = { x: 0, y: 0 };
        const POSITION_THRESHOLD = 2;        function calculateJoystickValues(event) {
            try {
                if (!isDragging) return;
                
                // ★追加: システム準備状況のチェック
                if (!isJoystickEnabled || !isSystemReady) {
                    console.log('Joystick operation blocked - system not ready');
                    return;
                }
                
                let clientX, clientY;
                if (event.type.startsWith('touch')) {
                    if (event.touches.length === 0) return;
                    clientX = event.touches[0].clientX;
                    clientY = event.touches[0].clientY;
                } else {
                    clientX = event.clientX;
                    clientY = event.clientY;
                }

                // ジオメトリが有効かチェック
                if (!joystickCenterX || !joystickCenterY || maxDisplacement <= 0) {
                    console.warn('Invalid joystick geometry detected, reinitializing...');
                    const rect = joystickBase.getBoundingClientRect();
                    joystickCenterX = rect.left + rect.width / 2;
                    joystickCenterY = rect.top + rect.height / 2;
                    maxDisplacement = Math.max((rect.width / 2 - 15), 50);
                    
                    if (maxDisplacement <= 0) {
                        console.error('Cannot calculate valid joystick geometry');
                        return;
                    }
                }

                // ジョイスティック中心からの相対位置計算
                let rawX = clientX - joystickCenterX;
                let rawY = clientY - joystickCenterY;

                // 円形境界に制限
                let angle = Math.atan2(rawY, rawX);
                let distance = Math.min(Math.sqrt(rawX*rawX + rawY*rawY), maxDisplacement);

                let handleX = distance * Math.cos(angle);
                let handleY = distance * Math.sin(angle);

                // 視覚的位置更新
                joystickHandle.style.transform = `translate(${handleX}px, ${handleY}px)`;

                // ★追加: 短時間操作のフィルタリング
                const operationDuration = Date.now() - dragStartTime;
                if (isDragging && operationDuration < MIN_DRAG_DURATION) {
                    // 短すぎる操作中は、見た目のハンドルは動かすがコマンドは送信しない
                    // これにより、意図しない「チョン突き」操作を無視する
                    return;
                }

                // 前回位置からの移動距離計算
                const movementDistance = Math.sqrt(
                    Math.pow(handleX - lastJoystickPosition.x, 2) + 
                    Math.pow(handleY - lastJoystickPosition.y, 2)
                );                const currentTime = Date.now();
                const timeSinceLastSend = currentTime - lastSentTime;                // ★修正: 座標計算とデバッグログの改善
                // 非ゼロ座標の場合は、同じ座標でも短い間隔で継続送信
                const isNonZeroPosition = Math.abs(handleX) > 3 || Math.abs(handleY) > 3; // 3ピクセル以上の位置
                
                // ★修正: コマンド送信頻度をスロットリング
                const shouldSend = timeSinceLastSend > COMMAND_THROTTLE_INTERVAL;
                
                  // ★修正: デバッグログを最小限に抑制（ちらつき軽減）
                // console.log(`[JOYSTICK] Mouse:(${clientX},${clientY}) Center:(${joystickCenterX},${clientY}) ` +
                //            `Raw:(${rawX},${rawY}) Handle:(${handleX.toFixed(1)},${handleY.toFixed(1)}) ` +
                //            `Distance:${distance.toFixed(1)}/${maxDisplacement} IsNonZero:${isNonZeroPosition} Send:${shouldSend}`);
                
                if (shouldSend) {
                    let angleDegrees = (angle * 180 / Math.PI + 360) % 360;
                    
                    // 正規化座標計算（-1.0 to 1.0）
                    const normalizedX = handleX / maxDisplacement;
                    const normalizedY = handleY / maxDisplacement;
                      // ★修正: 送信データのデバッグを最小限に（ちらつき軽減）
                    // console.log(`*** JOYSTICK SEND DATA ***`);
                    // console.log(`Visual Handle Position: (${handleX.toFixed(2)}, ${handleY.toFixed(2)})`);
                    // console.log(`Normalized: (${normalizedX.toFixed(3)}, ${normalizedY.toFixed(3)})`);
                    // console.log(`Angle: ${angleDegrees.toFixed(1)}°, Distance: ${distance.toFixed(1)}/${maxDisplacement}`);

                    const joystickData = { 
                        x: Math.round(handleX * 10) / 10, // 小数点1位で丸める
                        y: Math.round(handleY * 10) / 10, 
                        angle: Math.round(angleDegrees), 
                        max_d: Math.round(maxDisplacement * 10) / 10,
                        normalized_x: Math.round(normalizedX * 1000) / 1000,
                        normalized_y: Math.round(normalizedY * 1000) / 1000
                    };                    // ★修正: 送信ログを最小限に（ちらつき軽減）
                    // console.log('Sending joystick data:', JSON.stringify(joystickData));
                    
                    sendControlCommand('joystick', joystickData);
                    
                    lastSentTime = currentTime;
                    lastJoystickPosition = { x: handleX, y: handleY };
                    isJoystickActive = true;
                }
            } catch (error) {
                handleComponentError('Joystick', error, {
                    event: event.type,
                    center: `(${joystickCenterX}, ${joystickCenterY})`,
                    maxDisp: maxDisplacement
                });
            }
        }        function onDragStart(event) {
            try {
                // ★追加: システム準備状況のチェック
                if (!isJoystickEnabled || !isSystemReady) {
                    console.log('Joystick drag start blocked - system not ready');
                    event.preventDefault();
                    return;
                }
                
                // console.log('onDragStart called, event type:', event.type); // ★修正: ログ抑制
                isDragging = true;
                isJoystickActive = true;
                dragStartTime = Date.now(); // ★追加: 操作開始時間を記録
                joystickHandle.style.cursor = 'grabbing';
                
                event.stopPropagation();
                calculateJoystickValues(event);
                
                document.addEventListener('mousemove', onDrag);
                document.addEventListener('mouseup', onDragEnd);
                document.addEventListener('touchmove', onDrag, { passive: false });
                document.addEventListener('touchend', onDragEnd);
                event.preventDefault();
            } catch (error) {
                handleComponentError('JoystickDragStart', error);
            }
        }

        function onDrag(event) {
            try {
                if (!isDragging) return;
                
                // ★追加: システム準備状況のチェック
                if (!isJoystickEnabled || !isSystemReady) {
                    console.log('Joystick drag blocked - system not ready');
                    return;
                }
                
                // console.log('onDrag called, event type:', event.type); // ★修正: ログ抑制
                calculateJoystickValues(event);
                event.preventDefault();
            } catch (error) {
                handleComponentError('JoystickDrag', error);
            }
        }function onDragEnd() {
            try {
                if (!isDragging) return;
                isDragging = false;
                isJoystickActive = false;
                consecutiveZeroCommands = 0;
                joystickHandle.style.cursor = 'grab';
                joystickHandle.style.transform = 'translate(0px, 0px)';
                
                // ★修正: 停止信号を1回だけ、確実に送信する
                console.log('[JOYSTICK] ★DRAG END★ Sending a reliable stop signal.');
                
                // ★追加: maxDisplacement の安全性チェック
                const safeMaxDisplacement = maxDisplacement || 100; // フォールバック値
                
                // 即座に停止信号を送信
                sendControlCommand('joystick', { x: 0, y: 0, angle: 0, max_d: safeMaxDisplacement });
                lastJoystickPosition = { x: 0, y: 0 };
                lastSentTime = Date.now();
                
                document.removeEventListener('mousemove', onDrag);
                document.removeEventListener('mouseup', onDragEnd);
                document.removeEventListener('touchmove', onDrag);
                document.removeEventListener('touchend', onDragEnd);
            } catch (error) {
                handleComponentError('JoystickDragEnd', error);
            }
        }function initializeJoystick() {
            try {
                console.log('Initializing joystick...');
                
                // 要素の存在確認（より確実）
                const joystickBaseEl = joystickBase || document.getElementById('joystick-base');
                const joystickHandleEl = joystickHandle || document.getElementById('joystick-handle');
                
                if (!joystickBaseEl || !joystickHandleEl) {
                    console.error('Joystick elements not found!');
                    console.log('joystickBase found:', !!joystickBaseEl);
                    console.log('joystickHandle found:', !!joystickHandleEl);
                    throw new Error('Required joystick elements not found in DOM');
                }
                
                // DOM要素が完全に描画されるまで待機
                return new Promise((resolve) => {
                    setTimeout(() => {
                        try {
                            // ジオメトリの再計算（複数の方法で確実に）
                            const rect = joystickBaseEl.getBoundingClientRect();
                            const computedStyle = window.getComputedStyle(joystickBaseEl);
                            
                            console.log('Joystick base rect:', rect);
                            console.log('Joystick base computed style:', computedStyle.width, computedStyle.height);
                            console.log('Joystick base offset dimensions:', joystickBaseEl.offsetWidth, joystickBaseEl.offsetHeight);
                            
                            // 中心座標計算（viewport基準）
                            joystickCenterX = rect.left + rect.width / 2;
                            joystickCenterY = rect.top + rect.height / 2;
                            
                            // 最大変位計算（複数の値から最適なものを選択）
                            const rectWidth = rect.width;
                            const offsetWidth = joystickBaseEl.offsetWidth;
                            const parsedWidth = parseInt(computedStyle.width);
                            
                            const baseWidth = Math.max(rectWidth, offsetWidth, parsedWidth, 150); // 最小150px
                            const handleWidth = Math.max(joystickHandleEl.offsetWidth, 30); // 最小30px
                            
                            maxDisplacement = Math.max((baseWidth / 2 - handleWidth / 2 - 8), 40); // マージン8px、最小40px
                            
                            console.log(`*** JOYSTICK GEOMETRY CALCULATED ***`);
                            console.log(`Center: X=${joystickCenterX.toFixed(2)}, Y=${joystickCenterY.toFixed(2)}`);
                            console.log(`Dimensions - Rect: ${rectWidth}, Offset: ${offsetWidth}, Computed: ${parsedWidth}`);
                            console.log(`Selected base width: ${baseWidth}, Handle width: ${handleWidth}`);
                            console.log(`Max displacement: ${maxDisplacement.toFixed(2)}`);
                            
                            // 有効性チェック（より厳密）
                            if (joystickCenterX <= 0 || joystickCenterY <= 0 || maxDisplacement <= 20) {
                                console.warn(`Questionable geometry detected, using fallbacks...`);
                                
                                // フォールバック値の設定
                                if (joystickCenterX <= 0) joystickCenterX = window.innerWidth / 2;
                                if (joystickCenterY <= 0) joystickCenterY = window.innerHeight * 0.7;
                                if (maxDisplacement <= 20) maxDisplacement = 70; // 安全なデフォルト値
                                
                                console.log(`Fallback geometry: center(${joystickCenterX}, ${joystickCenterY}), maxDisp=${maxDisplacement}`);
                            }
                            
                            // イベントリスナー設定
                            setupJoystickEventListeners();
                            
                            // 成功ログ
                            const successMsg = `Joystick initialized: center(${joystickCenterX.toFixed(2)}, ${joystickCenterY.toFixed(2)}), radius=${maxDisplacement.toFixed(2)}`;
                            console.log(successMsg);
                            logToSerial('info', successMsg);
                            
                            resolve(true);
                        } catch (error) {
                            console.error('Joystick geometry calculation failed:', error);
                            handleComponentError('JoystickInit', error);
                            
                            // 最終フォールバック
                            joystickCenterX = window.innerWidth / 2;
                            joystickCenterY = window.innerHeight * 0.7;
                            maxDisplacement = 70;
                            
                            console.log('Using emergency fallback geometry');
                            resolve(false); // 初期化は失敗だが、基本的な動作は可能
                        }
                    }, 100); // 短縮した待機時間
                });
            } catch (error) {
                console.error('Joystick initialization error:', error);
                handleComponentError('JoystickInit', error);
                return Promise.resolve(false);
            }
        }

        function setupJoystickEventListeners() {
            console.log('Setting up joystick event listeners...');
            
            // ハンドルのイベントリスナー
            joystickHandle.addEventListener('mousedown', onDragStart);
            joystickHandle.addEventListener('touchstart', onDragStart, { passive: false });
            
            // ベースクリック/タッチでハンドル移動
            joystickBase.addEventListener('mousedown', function(event) {
                if (event.target === joystickBase && !isDragging) {
                    console.log('Joystick base clicked - moving handle to click position');
                    onDragStart(event);
                }
            });
              joystickBase.addEventListener('touchstart', function(event) {
                if (event.target === joystickBase && !isDragging) {
                    console.log('Joystick base touched - moving handle to touch position');
                    onDragStart(event);
                }
            }, { passive: false });
              // ★追加: より積極的な定期送信機能
            // 1. 高頻度送信（500ms間隔）
            setInterval(() => {
                if (isJoystickActive && isDragging) {
                    const currentTime = Date.now();
                    const timeSinceLastSend = currentTime - lastSentTime;
                    
                    // 最後の送信から500ms以上経過している場合、現在位置を強制再送信
                    if (timeSinceLastSend > 500) {
                        const currentPos = getCurrentJoystickPosition();
                        if (currentPos && (Math.abs(currentPos.x) > 3 || Math.abs(currentPos.y) > 3)) {
                            // ★修正: 高頻度送信ログを抑制（ちらつき軽減）
                            // console.log('[JOYSTICK] High-frequency resend - preventing motor stop');
                            const joystickData = {
                                x: Math.round(currentPos.x * 10) / 10,
                                y: Math.round(currentPos.y * 10) / 10,
                                angle: Math.round(currentPos.angle || 0),
                                max_d: Math.round(maxDisplacement * 10) / 10,
                                periodic_hf: true // 高頻度送信フラグ
                            };
                            sendControlCommand('joystick', joystickData);
                            lastSentTime = currentTime;
                        }
                    }
                }
            }, 500); // 500ms間隔
              // 2. 低頻度送信（1秒間隔）- ドラッグ終了後も維持
            setInterval(() => {
                // ★修正: 停止状態の確実な認識
                if (!isJoystickActive && !isDragging) {
                    // ジョイスティックが非アクティブで停止状態の場合、定期的に停止信号を送信
                    const currentTime = Date.now();
                    const timeSinceLastSend = currentTime - lastSentTime;
                      if (timeSinceLastSend > 2000) { // 2秒間隔で停止信号を送信
                        // ★修正: 定期停止ログを抑制（ちらつき軽減）
                        // console.log('[JOYSTICK] Periodic stop signal - ensuring motor stop');
                        sendControlCommand('joystick', { 
                            x: 0, 
                            y: 0, 
                            angle: 0, 
                            max_d: Math.round(maxDisplacement * 10) / 10,
                            periodic_stop: true // 定期停止信号フラグ
                        });
                        lastSentTime = currentTime;
                    }
                } else if (isJoystickActive && !isDragging) {
                    const currentTime = Date.now();
                    const timeSinceLastSend = currentTime - lastSentTime;
                    
                    // 最後の送信から1秒以上経過している場合、現在位置を再送信
                    if (timeSinceLastSend > 1000) {
                        const currentPos = getCurrentJoystickPosition();                        if (currentPos && (Math.abs(currentPos.x) > 5 || Math.abs(currentPos.y) > 5)) {
                            // ★修正: 低頻度送信ログを抑制（ちらつき軽減）
                            // console.log('[JOYSTICK] Low-frequency resend - maintaining position');
                            const joystickData = {
                                x: Math.round(currentPos.x * 10) / 10,
                                y: Math.round(currentPos.y * 10) / 10,
                                angle: Math.round(currentPos.angle || 0),
                                max_d: Math.round(maxDisplacement * 10) / 10,
                                periodic_lf: true // 低頻度送信フラグ
                            };
                            sendControlCommand('joystick', joystickData);
                            lastSentTime = currentTime;
                        }
                    }
                }
            }, 1000); // 1秒間隔
            
            // 現在のジョイスティック位置を取得する関数
            function getCurrentJoystickPosition() {
                if (!joystickHandle || !joystickBase) return null;
                
                const handleRect = joystickHandle.getBoundingClientRect();
                const baseRect = joystickBase.getBoundingClientRect();
                
                const baseCenterX = baseRect.left + baseRect.width / 2;
                const baseCenterY = baseRect.top + baseRect.height / 2;
                const handleCenterX = handleRect.left + handleRect.width / 2;
                const handleCenterY = handleRect.top + handleRect.height / 2;
                
                const x = handleCenterX - baseCenterX;
                const y = handleCenterY - baseCenterY;
                const angle = Math.atan2(y, x);
                
                return { x, y, angle };
            }
        }
)JS";

#endif // JS_JOYSTICK_H
