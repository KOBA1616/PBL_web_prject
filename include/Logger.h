// filepath: c:/Users/ichirou/Documents/PlatformIO/Projects/PBL_web_prject/include/Logger.h
#ifndef LOGGER_H
#define LOGGER_H

#include <Arduino.h> // For Stream (Serial)
#include <stdarg.h>  // For va_list

class Logger {
public:
    enum LogLevel {
        LOG_LEVEL_NONE,    // No logging
        LOG_LEVEL_ERROR,   // Only errors
        LOG_LEVEL_WARN,    // Warnings and errors
        LOG_LEVEL_INFO,    // Info, warnings, and errors
        LOG_LEVEL_DEBUG,   // Debug, info, warnings, and errors
        LOG_LEVEL_VERBOSE  // All messages
    };

    Logger(Stream& output, LogLevel level = LOG_LEVEL_INFO);

    void setLogLevel(LogLevel level);
    LogLevel getLogLevel() const;

    // Generic print/println methods (templated, so implemented in header)
    template<typename T>
    void print(T message, LogLevel level) {
        if (shouldLog(level)) {
            output_.print(message);
        }
    }

    template<typename T>
    void println(T message, LogLevel level) {
        if (shouldLog(level)) {
            output_.println(message);
        }
    }

    // Specific level methods for convenience
    template<typename T> void error(T message) { println(message, LOG_LEVEL_ERROR); }
    template<typename T> void warn(T message) { println(message, LOG_LEVEL_WARN); }
    template<typename T> void info(T message) { println(message, LOG_LEVEL_INFO); }
    template<typename T> void debug(T message) { println(message, LOG_LEVEL_DEBUG); }
    template<typename T> void verbose(T message) { println(message, LOG_LEVEL_VERBOSE); }

    // Methods for formatted printing (like printf)
    void printf(LogLevel level, const char *format, ...);
    void errorf(const char *format, ...);
    void warnf(const char *format, ...);
    void infof(const char *format, ...);
    void debugf(const char *format, ...);
    void verbosef(const char *format, ...);

    // System status logging methods
    void logSystemBooting();
    void logLittleFSInit();
    void logLittleFSMountResult(bool success);
    void logIndexFileStatus(bool exists, bool openedSuccessfully, int fileSize = 0);
    void logMotorControllerInit();
    void logAPInit();
    void logAPStatus(bool success, const char* ssid = nullptr, const char* ipAddress = nullptr);
    void logSetupComplete();

private:
    Stream& output_;
    LogLevel currentLogLevel_;
    char printfBuffer_[256]; // Buffer for vsnprintf

    bool shouldLog(LogLevel level) const;
};

#endif // LOGGER_H
