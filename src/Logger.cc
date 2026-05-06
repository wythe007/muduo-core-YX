#include <iostream>
#include <memory>
#include <mutex>

#include "Logger.h"
#include "Timestamp.h"
#include "AsyncLogging.h"

static std::once_flag g_log_init_flag;
static std::unique_ptr<AsyncLogging> g_asyncLog;

static void InitAsyncLog()
{
    g_asyncLog.reset(new AsyncLogging("muduo_server", 500 * 1000 * 1000));
    g_asyncLog->start();
}

// 获取日志唯一的实例对象 单例
Logger &Logger::instance()
{
    static Logger logger;
    return logger;
}

// 设置日志级别
void Logger::setLogLevel(int level)
{
    logLevel_ = level;
}

// 写日志 [级别信息] time : msg
void Logger::log(std::string msg)
{
    std::string pre = "";
    switch (logLevel_)
    {
    case INFO:
        pre = "[INFO]";
        break;
    case ERROR:
        pre = "[ERROR]";
        break;
    case FATAL:
        pre = "[FATAL]";
        break;
    case DEBUG:
        pre = "[DEBUG]";
        break;
    default:
        break;
    }

    std::call_once(g_log_init_flag, InitAsyncLog);

    std::string line = pre + Timestamp::now().toString() + " : " + msg + "\n";
    g_asyncLog->append(line.c_str(), line.length());
}