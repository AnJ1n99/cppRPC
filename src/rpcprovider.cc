#include "../include/mprpcprovider.h"
#include "../include/mprpcapplication.h"
#include "../include/logger.h"
#include "../include/zookeeperutil.h"
#include "muduo/net/Callbacks.h"
#include "../include/rpcheader.pb.h"

#include <google/protobuf/message.h>
#include <google/protobuf/descriptor.h>
#include <google/protobuf/stubs/callback.h>
#include <muduo/net/InetAddress.h>
#include <muduo/net/TcpServer.h>
#include <sys/types.h>


/*
service_name =>  service描述 =》 service* 记录服务对象 method_name  =>  method方法对象
json   protobuf
*/

// 这里是框架提供给外部使用的，可以发布rpc方法的函数接口
void RpcProvider::NotifyService(google::protobuf::Service* service) {
    ServiceInfo serviceInfo;
    // 获取服务对象的描述信息
    const google::protobuf::ServiceDescriptor* pserviceDesc = service->GetDescriptor();
    // 获取服务名字
    std::string serviceName = pserviceDesc->name();
    // 获取服务对象service的方法的数量
    int methodCnt = pserviceDesc->method_count();
    // 打印服务名字
    LOG_INFO("service_name:%s", serviceName.c_str());

    for (int i = 0; i < methodCnt; i++) {
        // 获取了服务对象指定下标的服务方法的描述（抽象描述） UserService   Login
        const google::protobuf::MethodDescriptor *pmethodDesc = pserviceDesc->method(i);
        std::string methodName = pmethodDesc->name();
        serviceInfo.m_methodMap.insert({methodName, pmethodDesc});

        LOG_INFO("method_name:%s", methodName.c_str());
    }

    serviceInfo.m_service = service;
    // 存储服务对象
    m_serviceMap.insert({serviceName, serviceInfo});
}

void RpcProvider::Run() {
    // 读取配置文件rpcserver的信息
    std::string ip = MprpcApplication::GetInstance().GetConfig().Load("rpcserverip");
    uint16_t port = static_cast<uint16_t>(stoi(MprpcApplication::GetInstance().GetConfig().Load("rpcserverport")));
    muduo::net::InetAddress address(ip, port);

    // 创建TCP服务器对象
    muduo::net::TcpServer server(&m_eventLoop, address, "RpcProvider");

    // 绑定连接回调和消息读写回调方法
    server.setConnectionCallback(std::bind(&RpcProvider::OnConnection, this, std::placeholders::_1));
    server.setMessageCallback(std::bind(&RpcProvider::OnMessage, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3));

    // 设置muduo库的线程数量
    server.setThreadNum(4);

    // 把当前rpc节点上要发布的服务全部注册到zk上面，让rpc client可以从zk上发现服务
    // session timeout   30s     zkclient 网络I/O线程  1/3 * timeout 时间发送ping消息
    ZkClient zkCli;
    zkCli.Start();

    // service 永久性节点 method_name 临时性节点
    for (auto& sp : m_serviceMap) {
        // service_path = "/UserServiceRpc"
        const std::string service_path = "/" + sp.first;
        // 在zk上创建永久性节点
        /*zk上服务对象名是永久的，临时性的节点是方法对象名和节点所携带的数据*/
        zkCli.Create(service_path.c_str(), nullptr, 0);

        for (auto& mp : sp.second.m_methodMap) {
            // method_path = "/UserServiceRpc/Login"
            const std::string method_path = service_path + "/" + mp.first;
            const std::string method_path_data = ip + ":" + std::to_string(port);
            // 在zk上创建临时性节点
            // ZOO_EPHEMERAL表示znode是一个临时性节点
            zkCli.Create(method_path.c_str(), method_path_data.c_str(), ZOO_EPHEMERAL);
        }
    }
    LOG_INFO("RpcProvider start service at ip: %s, port: %d", ip.c_str(), port);
    server.start();
    m_eventLoop.loop();
}

// 新的SOCKET连接回调
void RpcProvider::OnConnection(const muduo::net::TcpConnectionPtr& conn) {
    if (conn->connected()) {
        LOG_INFO("New RPC client connected: %s", conn->peerAddress().toIpPort().c_str());
    } else {
        // 连接断开处理
        LOG_INFO("RPC client disconnected: %s", conn->peerAddress().toIpPort().c_str());
        conn->shutdown();
    }
}

/*
在框架内部，RpcProvider和RpcConsumer协商好之间通信用的protobuf数据类型
service_name method_name args
定义proto的message类型，进行数据头的序列化和反序列化 service_name method_name
args_size 16 UserServiceLogin zhangsan123456
|                        |           |
|                        |           | 
header_size(4个字节) + header_str + args_str
10 "10"
10000 "1000000"
std::string   insert和copy方法
*/
// 已建立连接用户的读写事件回调s
// 如果远程有一个rpc服务的调用请求，那么OnMessage方法就会响应

void RpcProvider::OnMessage(const muduo::net::TcpConnectionPtr& conn,
                            muduo::net::Buffer* buffer,
                            muduo::Timestamp) 
{
    /* 1. 网络上接收的远程rpc调用请求的字符流    Login args  */
    std::string recvBuf = buffer->retrieveAllAsString();
    /* 2. 对收到的字符流反序列化  */

    // 从字符流中读取前4个字节的内容(header_size)
    uint32_t header_size = 0;
    recvBuf.copy((char*)&header_size, 4, 0);
    // 根据header_size读取数据头的原始字符流,反序列化数据
    std::string rpcHeaderStr = recvBuf.substr(4, header_size);
    mprpc::RpcHeader    rpcHeader;    std::string   serviceName;
    std::string         methodName;   uint32_t      argsSize;

    /* 3. 从反序列化的字符流中解析出service_name 和 method_name 和 args_str参数 */
    if (rpcHeader.ParseFromString(rpcHeaderStr)) {
        // 序列化成功
        serviceName = rpcHeader.service_name();
        methodName = rpcHeader.method_name();
        argsSize = rpcHeader.args_size();
    } else {
        // 解析数据头失败
        LOG_ERR("rpcHeader.ParseFromString error!");
        return;
    }
    // 获取rpc方法参数的字符流
    std::string argStr = recvBuf.substr(4 + header_size, argsSize);
    /*
       4.
       m_serviceMap是一个哈希表，我们之前将服务对象和方法对象保存在这个表里面，
       根据service_name和method_name可以从m_serviceMap中找到服务对象service和方法对象描述符method。
    */
    // 在m_serviceMap中查找service对象
    auto it = m_serviceMap.find(serviceName);
    if (it == m_serviceMap.end()) {
        LOG_ERR("Can not find service name %s", serviceName.c_str());
        return;
    }
    auto mit = it->second.m_methodMap.find(methodName);
    if (mit == it->second.m_methodMap.end()) {
        LOG_ERR("Can not find method name %s", methodName.c_str());
        return;
    }
    google::protobuf::Service *service = it->second.m_service;
    const google::protobuf::MethodDescriptor *method = mit->second;
    
    /*  5. 将args_str解码至request对象中
        之后request对象就可以这样使用了：request.name() = "zhangsan"  |
       request.pwd() = "123456"
    */
    google::protobuf::Message *request = service->GetRequestPrototype(method).New();
    if (!request->ParseFromString(argStr)) {
        LOG_ERR("request->ParseFromString error!");
        return;
    }
    google::protobuf::Message *response = service->GetResponsePrototype(method).New();

    // 给下面的method的调用，绑定一个Closure的回调函数
    google::protobuf::Closure* done = google::protobuf::NewCallback<RpcProvider, const muduo::net::TcpConnectionPtr&, google::protobuf::Message*>
                                                                    (this, &RpcProvider::SendRpcResponse, conn, response);

    // 在框架上根据远端rpc请求，调用当前rpc节点上发布的方法
    // new UserService().Login(controller, request, response, done)
    service->CallMethod(method, nullptr, request, response, done);
}

// Closure的回调操作，用于序列化rpc的响应和网络发送
void RpcProvider::SendRpcResponse(const muduo::net::TcpConnectionPtr& conn, google::protobuf::Message* response) {
    std::string responseStr;
    
    // 序列化
    if (response->SerializeToString(&responseStr)) {
        // 序列化成功后，通过网络把rpc方法的执行结果发送给rpc调用方
        conn->send(responseStr);
    } else {
        LOG_ERR("response->SerializeToString error!");
    }
    // 释放response对象  模拟http的短链接服务，由rpcprovider主动断开连接
    conn->shutdown();
    delete response;
}