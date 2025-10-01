#include "../include/WebServerManager.h"

WebServerManager::WebServerManager() : server_(80) {
}

void WebServerManager::begin() {
    setupRoutes();
    server_.begin();
    Serial.println("[HTTP] HTTP server started for serving web files.");
}

void WebServerManager::handleClient() {
    server_.handleClient();
}

void WebServerManager::setupRoutes() {
    server_.on("/", HTTP_GET, [this]() { this->handleRoot(); });
    server_.onNotFound([this]() { this->handleNotFound(); });
}

void WebServerManager::handleRoot() {
    String html = webContentManager_.getCompleteHTML();
    server_.send(200, "text/html; charset=utf-8", html);
}

void WebServerManager::handleNotFound() {
    server_.send(404, "text/plain", "File Not Found");
}
