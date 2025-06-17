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
        const sendInterval = 500; // 500ms間隔に変更（低頻度送信）
        const minSendInterval = 30;
        const maxSendInterval = 500; // 最大値も500msに調整
        let consecutiveZeroCommands = 0;
        let isJoystickActive = false;
        let lastJoystickPosition = { x: 0, y: 0 };
        const POSITION_THRESHOLD = 2;function calculateJoystickValues(event) {
            try {
                if (!isDragging) return;
                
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

                // 前回位置からの移動距離計算
                const movementDistance = Math.sqrt(
                    Math.pow(handleX - lastJoystickPosition.x, 2) + 
                    Math.pow(handleY - lastJoystickPosition.y, 2)
                );

                const currentTime = Date.now();
                const timeSinceLastSend = currentTime - lastSentTime;
                
                // 送信条件: 十分な時間経過 AND (動いている OR 初回送信)
                const shouldSend = timeSinceLastSend > 50 && (movementDistance > 1 || !isJoystickActive);
                
                if (shouldSend) {
                    let angleDegrees = (angle * 180 / Math.PI + 360) % 360;
                    
                    // 正規化座標計算（-1.0 to 1.0）
                    const normalizedX = handleX / maxDisplacement;
                    const normalizedY = handleY / maxDisplacement;
                    
                    console.log(`*** JOYSTICK DATA CALCULATION ***`);
                    console.log(`Raw mouse: (${clientX}, ${clientY})`);
                    console.log(`Center: (${joystickCenterX}, ${joystickCenterY})`);
                    console.log(`Raw offset: (${rawX}, ${rawY})`);
                    console.log(`Handle position: (${handleX.toFixed(2)}, ${handleY.toFixed(2)})`);
                    console.log(`Normalized: (${normalizedX.toFixed(3)}, ${normalizedY.toFixed(3)})`);
                    console.log(`Angle: ${angleDegrees.toFixed(1)}°, Distance: ${distance.toFixed(1)}/${maxDisplacement}`);

                    const joystickData = { 
                        x: Math.round(handleX * 10) / 10, // 小数点1位で丸める
                        y: Math.round(handleY * 10) / 10, 
                        angle: Math.round(angleDegrees), 
                        max_d: Math.round(maxDisplacement * 10) / 10,
                        normalized_x: Math.round(normalizedX * 1000) / 1000,
                        normalized_y: Math.round(normalizedY * 1000) / 1000
                    };                    console.log('Sending joystick data:', JSON.stringify(joystickData));
                    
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
        }

        function onDragStart(event) {
            try {
                console.log('onDragStart called, event type:', event.type);
                isDragging = true;
                isJoystickActive = true;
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
                console.log('onDrag called, event type:', event.type);
                calculateJoystickValues(event);
                event.preventDefault();
            } catch (error) {
                handleComponentError('JoystickDrag', error);
            }
        }

        function onDragEnd() {
            try {
                if (!isDragging) return;
                isDragging = false;
                isJoystickActive = false;
                consecutiveZeroCommands = 0;
                joystickHandle.style.cursor = 'grab';
                joystickHandle.style.transform = 'translate(0px, 0px)';
                
                // Send neutral position when joystick is released
                sendControlCommand('joystick', { x: 0, y: 0, angle: 0, max_d: maxDisplacement });
                lastJoystickPosition = { x: 0, y: 0 };
                
                document.removeEventListener('mousemove', onDrag);
                document.removeEventListener('mouseup', onDragEnd);
                document.removeEventListener('touchmove', onDrag);
                document.removeEventListener('touchend', onDragEnd);
            } catch (error) {
                handleComponentError('JoystickDragEnd', error);
            }
        }        function initializeJoystick() {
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
            }, { passive: false });        }
)JS";

#endif // JS_JOYSTICK_H
