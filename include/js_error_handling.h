// JavaScript Error Handling - エラーハンドリング専用
#ifndef JS_ERROR_HANDLING_H
#define JS_ERROR_HANDLING_H

#include <Arduino.h>

const char js_error_handling[] PROGMEM = R"JS(        // === ERROR HANDLING SYSTEM ===
        
        // ★追加: エラーログ送信の制限（ちらつき軽減）
        let lastErrorLogTime = 0;
        let lastErrorMessage = '';
        const ERROR_LOG_THROTTLE = 2000; // 2秒間隔でエラーログ送信を制限
        
        // Error logging function to send errors to Pico W serial console
        function logToSerial(level, message, filename = '', line = 0, column = 0) {
            // ★追加: エラーログのスロットリング
            const now = Date.now();
            if (level === 'error' && message === lastErrorMessage && (now - lastErrorLogTime) < ERROR_LOG_THROTTLE) {
                return; // 同じエラーメッセージで短時間内の場合はスキップ
            }
            
            if (level === 'error') {
                lastErrorMessage = message;
                lastErrorLogTime = now;
            }
            
            const errorData = {
                level: level,
                message: message,
                filename: filename,
                line: line,
                column: column,
                userAgent: navigator.userAgent,
                url: window.location.href,
                timestamp: new Date().toISOString()
            };
              // Send to server without waiting for response to avoid blocking UI
            fetch('/log', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json; charset=utf-8',
                    'Accept': 'text/plain; charset=utf-8'
                },
                body: JSON.stringify(errorData)
            }).catch(err => {
                // Silently ignore logging errors to avoid infinite loops
                console.error('Failed to send log to server:', err);
            });
        }

        // Global error handler
        window.addEventListener('error', function(event) {
            logToSerial('error', 
                `JavaScript Error: ${event.error ? event.error.message : event.message}`, 
                event.filename, 
                event.lineno, 
                event.colno
            );
        });

        // Unhandled promise rejection handler
        window.addEventListener('unhandledrejection', function(event) {
            logToSerial('error', `Unhandled Promise Rejection: ${event.reason}`);
        });

        // Custom console override to capture console.error calls
        const originalConsoleError = console.error;
        console.error = function(...args) {
            logToSerial('error', args.join(' '));
            originalConsoleError.apply(console, args);
        };

        // Enhanced error handler with component tracking
        function handleComponentError(component, error, context = {}) {
            const errorMessage = `[${component}] ${error.message || error}`;
            logToSerial('error', errorMessage);
            console.error(errorMessage, context);
            
            // Visual error indication
            const statusDisplay = document.getElementById('status_display');
            if (statusDisplay) {
                statusDisplay.textContent = `Error in ${component}: ${error.message || error}`;
                statusDisplay.style.backgroundColor = '#ffcccc';
                statusDisplay.style.color = '#cc0000';
            }
        }

        // Log page load
        logToSerial('info', 'Web interface loaded successfully');
)JS";

#endif // JS_ERROR_HANDLING_H
