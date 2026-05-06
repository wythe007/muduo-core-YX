#include <sys/epoll.h>

#include "Channel.h"
#include "EventLoop.h"
#include "Logger.h"

const int Channel::kNoneEvent = 0; //空事件
const int Channel::kReadEvent = EPOLLIN | EPOLLPRI; //读事件（普通读+紧急数据读）
const int Channel::kWriteEvent = EPOLLOUT; //写事件

// EventLoop: ChannelList Poller
Channel::Channel(EventLoop *loop, int fd)
    : loop_(loop) // 该Channel所属的EventLoop（Reactor核心）
    , fd_(fd) // 管理的文件描述符（如Socket fd）
    , events_(0) //要监听的事件（比如EPOLLIN | EPOLLOUT）
    , revents_(0)// epoll返回的就绪事件（实际发生的事件）
    , index_(-1) // fd在Poller（epoll）中的状态标记（-1=未注册，0=已注册，1=待删除）
    , tied_(false)// 是否绑定了TcpConnection对象（解决生命周期问题）
{
}

Channel::~Channel()
{
}

// channel的tie方法什么时候调用过?  TcpConnection => channel
/**
 * TcpConnection中注册了Channel对应的回调函数，传入的回调函数均为TcpConnection
 * 对象的成员方法，因此可以说明一点就是：Channel的结束一定晚于TcpConnection对象！
 * 此处用tie去解决TcpConnection和Channel的生命周期时长问题，从而保证了Channel对象能够在
 * TcpConnection销毁前销毁。
 **/
void Channel::tie(const std::shared_ptr<void> &obj)
{
    tie_ = obj; // tie_为weak_ptr
    tied_ = true;
}
//update 和remove => EpollPoller 更新channel在poller中的状态
/**
 * 当改变channel所表示的fd的events事件后，update负责再poller里面更改fd相应的事件epoll_ctl
 **/
void Channel::update()
{
    // 通过channel所属的eventloop，调用poller的相应方法，注册fd的events事件
    loop_->updateChannel(this);
}

// 在channel所属的EventLoop中把当前的channel删除掉
void Channel::remove()
{
    loop_->removeChannel(this);
}
 //handleEvent------先检查绑定的 TcpConnection 是否存活，存活则调用真正的事件处理函数 handleEventWithGuard。
void Channel::handleEvent(Timestamp receiveTime) //事件处理入口   
{
    if (tied_)// 如果绑定了TcpConnection
    {
        std::shared_ptr<void> guard = tie_.lock();//tie_提升为shared_ptr
        if (guard) // TcpConnection还在，处理事件
        {
            handleEventWithGuard(receiveTime);
        }
        // 如果提升失败了 就不做任何处理 说明Channel的TcpConnection对象已经不存在了
    }
    else
    {
        handleEventWithGuard(receiveTime);
    }
}

void Channel::handleEventWithGuard(Timestamp receiveTime) //事件处理核心
{
    LOG_INFO("channel handleEvent revents:%d\n", revents_);
   // 1. 处理关闭事件（EPOLLHUP：连接挂断，比如客户端关闭写端）
    if ((revents_ & EPOLLHUP) && !(revents_ & EPOLLIN)) // 当TcpConnection对应Channel 通过shutdown 关闭写端 epoll触发EPOLLHUP
    {
        if (closeCallback_)
        {
            closeCallback_();// 触发关闭回调（比如TcpConnection::handleClose）
        }
    }
    // 2. 处理错误事件（EPOLLERR：fd出错）
    if (revents_ & EPOLLERR)
    {
        if (errorCallback_)
        {
            errorCallback_();// 触发错误回调
        }
    }
      // 3. 处理读事件（EPOLLIN：普通读；EPOLLPRI：紧急数据读）
    if (revents_ & (EPOLLIN | EPOLLPRI))
    {
        if (readCallback_)
        {
            readCallback_(receiveTime);// 触发读回调（比如TcpConnection::handleRead）
        }
    }
     // 4. 处理写事件（EPOLLOUT：可写）
    if (revents_ & EPOLLOUT)
    {
        if (writeCallback_)
        {
            writeCallback_();// 触发写回调（比如TcpConnection::handleWrite）

        }
    }
}