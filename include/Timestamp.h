#pragma once

#include <iostream>
#include <string>

class Timestamp //时间抽象、事件追溯和性能监控的作用
{
public:
    Timestamp(); //构造函数
    explicit Timestamp(int64_t microSecondsSinceEpoch); //explicit --防止构造函数被用于隐式类型转换
    static Timestamp now();//成员函数属于类本身，而不是类的某个实例
    std::string toString() const;

private:
    int64_t microSecondsSinceEpoch_;
};