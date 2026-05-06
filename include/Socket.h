#pragma once

#include "noncopyable.h"

class InetAddress;

// 封装socket fd
class Socket : noncopyable
{
public:
    explicit Socket(int sockfd): sockfd_(sockfd){}
    ~Socket();

    int fd() const { return sockfd_; }//获取sockfd

    void bindAddress(const InetAddress &localaddr);//绑定地址信息
    void listen();//监听
    int accept(InetAddress *peeraddr);//接受连接

    void shutdownWrite();//关闭写端

    void setTcpNoDelay(bool on);
    void setReuseAddr(bool on);
    void setReusePort(bool on);
    void setKeepAlive(bool on);

private:
    const int sockfd_;
};
