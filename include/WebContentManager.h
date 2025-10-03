// Web Content Manager - HTML/CSS/JS統合管理
#ifndef WEB_CONTENT_MANAGER_H
#define WEB_CONTENT_MANAGER_H

#include <Arduino.h>

class WebContentManager {
public:
    WebContentManager();
    String getCompleteHTML();
    
    // --- Debug and Modular Access Methods (Currently Unused) ---
    // These methods are kept for debugging and future modular content delivery
    String getMinimalHTML();  // デバッグ用簡易版

    // 個別コンテンツ取得
    String getHTMLBase();
    String getCSSStyles();
    String getJavaScriptCore();
    String getJavaScriptJoystick();
    String getJavaScriptErrorHandling();

    // デバッグ機能
    void enableDebugMode(bool enable) { debugMode_ = enable; }
    void enableVerboseLogging(bool enable) { verboseLogging_ = enable; }

private:
    bool debugMode_;
    bool verboseLogging_;

    // 内部コンテンツ構築
    String buildHTMLHeader();
    String buildHTMLBody();
    String buildHTMLFooter();
};

#endif // WEB_CONTENT_MANAGER_H
