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

    // Build complete HTML (HTTP POST version - no WebSocket)
    html = String(html_header);
    html += String(css_styles);
    html += String(html_body_start);

    // Add JavaScript modules
    html += String(js_error_handling);
    html += String(js_core);
    html += String(js_joystick);
    
    // Close HTML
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
