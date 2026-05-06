#include "LogFile.h"
#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <sys/time.h>

LogFile::LogFile(const std::string& basename,
                 off_t rollSize,
                 int flushInterval,
                 int checkEveryN)
  : basename_(basename),
    rollSize_(rollSize),
    flushInterval_(flushInterval),
    checkEveryN_(checkEveryN),
    count_(0),
    startOfPeriod_(0),
    lastRoll_(0),
    lastFlush_(0),
    fp_(nullptr)
{
    rollFile();
}

LogFile::~LogFile()
{
    if (fp_) {
        ::fclose(fp_);
    }
}

void LogFile::append(const char* logline, int len)
{
    append_unlocked(logline, len);
}

void LogFile::flush()
{
    if (fp_) {
        ::fflush(fp_);
    }
}

void LogFile::append_unlocked(const char* logline, int len)
{
    if (!fp_) return;

    size_t written = 0;
    while (written != static_cast<size_t>(len)) {
        size_t remain = len - written;
        size_t n = ::fwrite_unlocked(logline + written, 1, remain, fp_);
        if (n != remain) {
            int err = ferror(fp_);
            if (err) {
                fprintf(stderr, "LogFile::append_unlocked failed %d\n", err);
                break;
            }
        }
        written += n;
    }

    if (ftell(fp_) > rollSize_) {
        rollFile();
    } else {
        ++count_;
        if (count_ >= checkEveryN_) {
            count_ = 0;
            time_t now = ::time(NULL);
            if (now - lastFlush_ > flushInterval_) {
                lastFlush_ = now;
                flush();
            }
        }
    }
}

bool LogFile::rollFile()
{
    time_t now = 0;
    std::string filename;
    
    struct timeval tv;
    gettimeofday(&tv, NULL);
    now = tv.tv_sec;
    
    struct tm tm_time;
    localtime_r(&now, &tm_time);
    
    char buf[128];
    snprintf(buf, sizeof buf, "%s.%04d%02d%02d-%02d%02d%02d.log", 
             basename_.c_str(),
             tm_time.tm_year + 1900, tm_time.tm_mon + 1, tm_time.tm_mday,
             tm_time.tm_hour, tm_time.tm_min, tm_time.tm_sec);
             
    filename = buf;

    if (now > lastRoll_) {
        lastRoll_ = now;
        lastFlush_ = now;
        startOfPeriod_ = now;
        if (fp_) {
            ::fclose(fp_);
        }
        fp_ = ::fopen(filename.c_str(), "ae"); 
        if (fp_) {
            ::setbuffer(fp_, buffer_, sizeof buffer_);
        }
        return true;
    }
    return false;
}
