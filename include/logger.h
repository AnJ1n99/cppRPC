#pragma once
#include "lockqueue.h"
#include <string>

enum class LogLevel {
    INFO,
    ERROR
};

class Logger {
public:
    // Get the singleton instance
    static Logger& GetInstance();
    // Set the logging level
    void SetLogLevel(LogLevel level);
    // Log a message (thread-safe)
    void Log(const std::string &message);


private:
    // Private constructor for singleton
    Logger();
    // Deleted copy constructor and assignment operator
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
private:
    LogLevel _logLevel;
    LockQueue<std::string> _logQueue;
};

// 定义宏 LOG_INFO("xxx %d %s", 20, "xxxx")
#define LOG_INFO(logmsgformat, ...) \
    do \
    {  \
        Logger &logger = Logger::GetInstance(); \
        logger.SetLogLevel(LogLevel::INFO); \
        char c[1024] = {0}; \
        snprintf(c, 1024, logmsgformat, ##__VA_ARGS__); \
        logger.Log(c); \
    } while(0)

#define LOG_ERR(logmsgformat, ...) \
    do \
    {  \
        Logger &logger = Logger::GetInstance(); \
        logger.SetLogLevel(LogLevel::ERROR); \
        char c[1024] = {0}; \
        snprintf(c, 1024, logmsgformat, ##__VA_ARGS__); \
        logger.Log(c); \
    } while(0)
