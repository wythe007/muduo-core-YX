#include "AsyncLogging.h"
#include "LogFile.h"
#include "Timestamp.h"
#include <string.h>

AsyncLogging::AsyncLogging(const std::string& basename, off_t rollSize, int flushInterval)
    : flushInterval_(flushInterval),
      running_(false),
      basename_(basename),
      rollSize_(rollSize),
      thread_(std::bind(&AsyncLogging::threadFunc, this), "Logging"),
      mutex_(),
      cond_(),
      currentBuffer_(new Buffer),
      nextBuffer_(new Buffer),
      buffers_()
{
    currentBuffer_->bzero();
    nextBuffer_->bzero();
    buffers_.reserve(16);
}

AsyncLogging::~AsyncLogging()
{
    if (running_) {
        stop();
    }
}

void AsyncLogging::append(const char* logline, int len)
{
    std::unique_lock<std::mutex> lock(mutex_);//开始加锁
    //将日志写入 currentBuffer_
    if (currentBuffer_->avail() > len) {
        currentBuffer_->append(logline, len);
    } else {
        buffers_.push_back(std::move(currentBuffer_));
        if (nextBuffer_) {
            currentBuffer_ = std::move(nextBuffer_);
        } else {
            currentBuffer_.reset(new Buffer); 
        }
        currentBuffer_->append(logline, len);
        cond_.notify_one();
    }
    // 2. 释放锁：函数执行完毕，lock 对象出栈被析构，锁自动释放
}

void AsyncLogging::threadFunc()
{
    LogFile output(basename_, rollSize_, flushInterval_);
    BufferPtr newBuffer1(new Buffer);
    BufferPtr newBuffer2(new Buffer);
    newBuffer1->bzero();
    newBuffer2->bzero();
    BufferVector buffersToWrite;
    buffersToWrite.reserve(16);

    while (running_) {
        {//准备新缓冲区，当前缓冲区写满后，直接从这里取
            //获取锁
            std::unique_lock<std::mutex> lock(mutex_);
            //睡眠与自动释放锁（ wait_for 会自动释放锁，被唤醒后自动重新加锁）
            if (buffers_.empty()) { //超时唤醒机制，每隔3秒后台线程被强行唤醒一次
                cond_.wait_for(lock, std::chrono::seconds(flushInterval_));
            }
            //被唤醒后（已重新拿到锁），执行瞬间交换
            buffers_.push_back(std::move(currentBuffer_));
            currentBuffer_ = std::move(newBuffer1);
            buffersToWrite.swap(buffers_);
            if (!nextBuffer_) {
                nextBuffer_ = std::move(newBuffer2);
            }
        }// <--- 作用域终点！(4. 释放锁)

        if (buffersToWrite.size() > 25) {//相当于100MB的日志
            char buf[256];
            snprintf(buf, sizeof buf, "Dropped log messages at %s, %zd larger buffers\n",
                     Timestamp::now().toString().c_str(),
                     buffersToWrite.size() - 2);
            fputs(buf, stderr);
            output.append(buf, static_cast<int>(strlen(buf)));
            buffersToWrite.erase(buffersToWrite.begin() + 2, buffersToWrite.end());
        }
        // 5. 无锁状态下的磁盘 I/O
        for (const auto& buffer : buffersToWrite) { // 调用logfile去写磁盘
            output.append(buffer->data(), buffer->length());
        }

        if (buffersToWrite.size() > 2) {
            buffersToWrite.resize(2);
        }

        if (!newBuffer1) {
            newBuffer1 = std::move(buffersToWrite.back());
            buffersToWrite.pop_back();
            newBuffer1->reset();
        }

        if (!newBuffer2) {
            newBuffer2 = std::move(buffersToWrite.back());
            buffersToWrite.pop_back();
            newBuffer2->reset();
        }

        buffersToWrite.clear();
        output.flush();
    }
    output.flush();
}
