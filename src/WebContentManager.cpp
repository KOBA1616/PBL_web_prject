// Web Content Manager Implementation
#include "WebContentManager.h"
#include "html_base.h"
#include "css_styles.h"
#include "js_error_handling.h"
#include "js_core.h"
#include "js_joystick.h"

WebContentManager::WebContentManager() : debugMode_(false), verboseLogging_(false) {
}

String WebContentManager::getCompleteHTML() {
    String html;
    
    // Build complete HTML
    html = String(html_header);
    html += String(css_styles);
    html += String(html_body_start);
    
    // Add JavaScript modules in order
    html += String(js_error_handling);
    html += String(js_core);
    html += String(js_joystick);    // Add initialization script
    html += R"JS(
        // === INITIALIZATION ===
        document.addEventListener('DOMContentLoaded', async function(event) {
            console.log('DOM Content Loaded - Starting system initialization');

            try {
                // 1. DOM要素の取得と確認 (必須要素)
                if (!statusDisplay || !startButton || !joystickBase) {
                    console.error('Critical UI elements not found! Initialization cannot proceed.');
                    // ユーザーにエラーを通知するフォールバック
                    const body = document.body;
                    if (body) {
                        body.innerHTML = '<div style="color: red; font-size: 24px; text-align: center; padding: 50px;">' +
                                         'Error: UI components failed to load. Please refresh the page.</div>';
                    }
                    return;
                }
                console.log('✓ Critical UI elements found.');

                // 2. システム状態の明示的初期化
                console.log('Initializing system state variables...');
                isSystemReady = false;
                isJoystickEnabled = false;
                if (typeof seenObjects !== 'undefined') {
                    seenObjects.clear();
                }
                console.log('✓ System state variables initialized.');

                // 3. UIの初期状態設定
                statusDisplay.textContent = 'Initializing...';
                startButton.disabled = false; // STARTボタンは常に有効
                if(stopButton) stopButton.disabled = true;  // STOPボタンは初期状態では無効
                updateUICalibrationStatus(false); // ジョイスティックとUIを未キャリブレーション状態に
                console.log('✓ UI initialized to default state.');

                // 4. 非同期コンポーネントの初期化
                console.log('Starting async component initialization...');
                
                const joystickInitialized = await initializeJoystick();
                if (joystickInitialized) {
                    console.log('✓ Joystick initialization successful');
                } else {
                    console.error('✗ Joystick initialization failed');
                    // ジョイスティック初期化失敗は致命的ではない場合がある
                    statusDisplay.textContent = 'Joystick failed. Try refreshing.';
                }

                // 5. イベントリスナーと監視の開始
                setupButtonEventListeners();
                startSystemMonitoring();

                console.log('✓ System initialization sequence completed.');

            } catch (error) {
                console.error('A critical error occurred during system initialization:', error);
                handleComponentError('SystemInit', error);
                
                // ユーザーにエラーを通知する最終フォールバック
                if (statusDisplay) {
                    statusDisplay.textContent = 'System Error. Please refresh.';
                }
                if (startButton) {
                    startButton.disabled = true; // エラー時は操作不能に
                }
            }
        });
    )JS";
    
    html += String(html_footer);
    
    if (debugMode_) {
        Serial.printf("[WebContentManager] Generated HTML size: %d bytes\n", html.length());
    }
    
    return html;
}

String WebContentManager::getMinimalHTML() {
    // デバッグ用の最小限HTML
    return R"HTML(
<!DOCTYPE html>
<html>
<head>
    <title>Pico W Debug</title>
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
</head>
<body>
    <h1>Debug Mode</h1>
    <button onclick="fetch('/control', {method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify({action:'ping'})}).then(r=>r.json()).then(d=>alert(JSON.stringify(d)))">Test Connection</button>
    <div id="status">Ready for debug</div>
</body>
</html>
)HTML";
}

String WebContentManager::getHTMLBase() {
    return String(html_header) + String(html_body_start) + String(html_footer);
}

String WebContentManager::getCSSStyles() {
    return String(css_styles);
}

String WebContentManager::getJavaScriptCore() {
    return String(js_core);
}

String WebContentManager::getJavaScriptJoystick() {
    return String(js_joystick);
}

String WebContentManager::getJavaScriptErrorHandling() {
    return String(js_error_handling);
}
