// filepath: c:/Users/ichirou/Documents/PlatformIO/Projects/PBL_web_prject/src/Logger.cpp
#include "Logger.h"

Logger::Logger(Stream& output, LogLevel level)
    : output_(output), currentLogLevel_(level) {
}

void Logger::setLogLevel(LogLevel level) {
    currentLogLevel_ = level;
}

Logger::LogLevel Logger::getLogLevel() const {
    return currentLogLevel_;
}

bool Logger::shouldLog(LogLevel level) const {
    return level <= currentLogLevel_ && currentLogLevel_ != LOG_LEVEL_NONE;
}

void Logger::printf(LogLevel level, const char *format, ...) {
    if (shouldLog(level)) {
        va_list args;
        va_start(args, format);
        vsnprintf(printfBuffer_, sizeof(printfBuffer_), format, args);
        va_end(args);
        output_.print(printfBuffer_);
    }
}

void Logger::errorf(const char *format, ...) {
    if (shouldLog(LOG_LEVEL_ERROR)) {
        va_list args;
        va_start(args, format);
        vsnprintf(printfBuffer_, sizeof(printfBuffer_), format, args);
        va_end(args);
        output_.print("[ERROR] ");
        output_.println(printfBuffer_);
    }
}

void Logger::warnf(const char *format, ...) {
    if (shouldLog(LOG_LEVEL_WARN)) {
        va_list args;
        va_start(args, format);
        vsnprintf(printfBuffer_, sizeof(printfBuffer_), format, args);
        va_end(args);
        output_.print("[WARN] ");
        output_.println(printfBuffer_);
    }
}

void Logger::infof(const char *format, ...) {
    if (shouldLog(LOG_LEVEL_INFO)) {
        va_list args;
        va_start(args, format);
        vsnprintf(printfBuffer_, sizeof(printfBuffer_), format, args);
        va_end(args);
        // output_.print("[INFO] "); // Optional prefix
        output_.println(printfBuffer_);
    }
}

void Logger::debugf(const char *format, ...) {
    if (shouldLog(LOG_LEVEL_DEBUG)) {
        va_list args;
        va_start(args, format);
        vsnprintf(printfBuffer_, sizeof(printfBuffer_), format, args);
        va_end(args);
        output_.print("[DEBUG] ");
        output_.println(printfBuffer_);
    }
}

void Logger::verbosef(const char *format, ...) {
    if (shouldLog(LOG_LEVEL_VERBOSE)) {
        va_list args;
        va_start(args, format);
        vsnprintf(printfBuffer_, sizeof(printfBuffer_), format, args);
        va_end(args);
        output_.print("[VERBOSE] ");
        output_.println(printfBuffer_);
    }
}

// System status logging method implementations
void Logger::logSystemBooting() {
    infof("System: Booting up...");
}

void Logger::logLittleFSInit() {
    infof("System: Initializing LittleFS...");
}

void Logger::logLittleFSMountResult(bool success) {
    if (success) {
        infof("System: LittleFS mounted successfully.");
    } else {
        errorf("System Error: Failed to mount LittleFS. Halting.");
    }
}

void Logger::logIndexFileStatus(bool exists, bool openedSuccessfully, int fileSize) {
    if (exists) {
        if (openedSuccessfully) {
            infof("FS Check: /index.html found (Size: %d bytes).", fileSize);
        } else {
            warnf("FS Check: /index.html found but could not be opened.");
        }
    } else {
        warnf("FS Check Warning: /index.html NOT FOUND in LittleFS. Ensure it has been uploaded.");
    }
}

void Logger::logMotorControllerInit() {
    infof("System: Initializing MotorController...");
}

void Logger::logAPInit() {
    infof("System: Setting up Access Point...");
}

void Logger::logAPStatus(bool success, const char* ssid, const char* ipAddress) {
    if (success) {
        infof("Access Point '%s' started successfully!", ssid);
        infof("AP IP Address: %s", ipAddress);
    } else {
        errorf("Failed to start Access Point. System halted.");
    }
}

void Logger::logSetupComplete() {
    infof("System: Setup complete. Ready.");
}
