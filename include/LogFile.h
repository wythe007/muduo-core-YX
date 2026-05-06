#pragma once

#include <string>
#include <memory>
#include "noncopyable.h"

class LogFile : noncopyable
{
public:
    LogFile(const std::string& basename,
            off_t rollSize = 1024*1024*1024,
            int flushInterval = 3,
            int checkEveryN = 1024);
    ~LogFile();

    void append(const char* logline, int len);
    void flush();
    bool rollFile();

private:
    void append_unlocked(const char* logline, int len);

    const std::string basename_;
    const off_t rollSize_;
    const int flushInterval_;
    const int checkEveryN_;

    int count_;
    time_t startOfPeriod_;
    time_t lastRoll_;
    time_t lastFlush_;
    FILE* fp_;

    char buffer_[64*1024]; 
};
