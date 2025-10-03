#include "../include/logger.h"
#include <iostream>
#include <ctime>
#include <fstream>
#include <sstream>
#include <thread>
#include <iomanip>

Logger& Logger::GetInstance() {
    // C++11及以上，局部静态变量线程安全
    static Logger instance; 
    return instance;
}

Logger::Logger() : _logLevel(LogLevel::INFO) {
    std::thread writeLogTask([&]() {
        std::ofstream logFile;
        // check date change
        int currentDay = -1;

        while (true) {
            // 获取当前时间
            auto now = std::chrono::system_clock::now();
            std::time_t now_c = std::chrono::system_clock::to_time_t(now);
            std::tm now_tm = *std::localtime(&now_c);

            // open the log file for the current day if not already open
            if (now_tm.tm_mday != currentDay) {
                if (logFile.is_open()) {
                    logFile.close();
                }

                std::ostringstream oss;
                oss << (now_tm.tm_year + 1900) << "-"
                    << (now_tm.tm_mon + 1) << "-"
                    << now_tm.tm_mday << "-log.txt";

                logFile.open(oss.str(), std::ios::app);

                if (!logFile) {
                    std::cerr<< oss.str() <<" logger file open error!" << std::endl;
                    std::exit(EXIT_FAILURE);
                }

                currentDay = now_tm.tm_mday;
            }

            // take log message from the queue
            std::string msg = _logQueue.Pop();

            // format time stamp
            std::ostringstream time_ss;
            time_ss << std::put_time(&now_tm, "%H:%M:%S")
                    << " =>[" << (_logLevel == LogLevel::INFO ? "info" : "error") << "] ";
            
            msg.insert(0, time_ss.str());
            msg.append("\n");

            // write to file
            logFile << msg;
            logFile.flush(); // 确保日志及时写入文件
        }
    });
    writeLogTask.detach(); // 分离线程，使其在后台运行
}

void Logger::SetLogLevel(LogLevel level) {
    _logLevel = level;
}

/*put the msg into buffer*/
void Logger::Log(const std::string &message) {
    _logQueue.Push(message);
}