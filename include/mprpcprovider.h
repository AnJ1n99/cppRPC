#pragma once

#include "muduo/net/Callbacks.h"
#include "muduo/net/EventLoop.h"
#include <google/protobuf/message.h>
#include <google/protobuf/service.h>
#include <unordered_map>

class RpcProvider {
public:
    // 将UserService服务对象及其提供的对象预发布。cpp传递对象的时候传递基类指针指向派生类
    void NotifyService(google::protobuf::Service *service);

    // 启动rpc服务节点
    void Run();

private:
    // 创建eventLoop
    /*EventLoop 本质上是一个事件循环，它不断地检查各种事件源（如网络事件、定时器事件等），并在事件发生时触发相应的回调函数。
    这种机制使得程序能够高效地处理大量并发事件，而无需为每个事件创建一个线程。*/
    muduo::net::EventLoop m_eventLoop;

    // serveice服务类消息
    struct ServiceInfo {
        // save service object
        google::protobuf::Service *m_service;
        // save service method
        std::unordered_map<std::string, const google::protobuf::MethodDescriptor *> m_methodMap;
    };

    // 存储注册成功的服务对象和其服务方法的所有信息 
    std::unordered_map<std::string, ServiceInfo> m_serviceMap;

    // 新的socket连接回调
    void OnConnection(const muduo::net::TcpConnectionPtr&);
    // 已建立连接用户的读写事件回调
    void OnMessage(const muduo::net::TcpConnectionPtr&, muduo::net::Buffer*, muduo::Timestamp);
    //Closure回调操作, 序列化RPC的相应和网络发送  
    void SendRpcResponse(const muduo::net::TcpConnectionPtr&, google::protobuf::Message*);
};