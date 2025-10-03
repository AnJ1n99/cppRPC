/* this file is calleeEnd code, which provides Login method what caller want */

#include "../user.pb.h"
#include "../../include/mprpcapplication.h"
#include "../../include/mprpcprovider.h"
#include <iostream>
#include <string>


/* UserService原来是一个本地服务，提供了两个进程内的本地方法，Login和GetFriendLists */
/* RPC服务提供者使用 */
class UserService : public fixbug::UserServiceRpc {
public:

    /* 业务层代码，这里简化处理，仅作打印 */
    bool Login(std::string name, std::string pwd) 
    {
        std::cout << "doing local service: Login" << std::endl;
        std::cout << "name: " << name << " pwd: " << pwd << std::endl;
        return true;
    }

    bool Register(uint32_t id, std::string name, std::string pwd)
    {
        std::cout << "doing local service: Register" << std::endl;
        std::cout << "id:" << id << "name:" << name << " pwd:" << pwd << std::endl;
        return true;
    }

    /*  重写基类UserServiceRpc的虚函数Login 下面这些方法都是框架直接调用的
        1. caller   ===>   Login(LoginRequest)  => muduo =>   callee 
        2. callee   ===>   Login(LoginRequest)  => 交到下面重写的这个Login方法上了
    */
    void Login(::google::protobuf::RpcController* controller,
                const ::fixbug::LoginRequest* request,
                ::fixbug::LoginResponse* response,
                ::google::protobuf::Closure* done) override
    {
        // 框架给业务上报了请求参数LoginRequest，应用获取相应数据做本地业务
        std::string name = request->name();
        std::string pwd = request->pwd();

        // 本地业务
        bool login_result = Login(name, pwd);

        // 把响应写入LoginResponse
        fixbug::ResultCode* code = response->mutable_result();
        code->set_errcode(0);
        code->set_errmsg("");
        response->set_sucess(login_result);

        // 执行回调操作，响应已经写入response。序列化和网络发送均由框架完成
        // Call SendRpcResponse function
        done->Run();
    }

    void Register(::google::protobuf::RpcController* controller,
                       const ::fixbug::RegisterRequest* request,
                       ::fixbug::RegisterResponse* response,
                       ::google::protobuf::Closure* done) override
    {
        uint32_t id = request->id();
        std::string name = request->name();
        std::string pwd = request->pwd();

        bool ret = Register(id, name, pwd);

        response->mutable_result()->set_errcode(0);
        response->mutable_result()->set_errmsg("");
        response->set_sucess(ret);

        done->Run();
    }
};

int main(int argc, char** argv)
{
    // 1. 初始化RPC服务框架
    MprpcApplication::Init(argc, argv);

    // 2. provider是一个RPC网络服务对象，把UserService对象发布到rpc节点上
    RpcProvider provider;
    provider.NotifyService(new UserService()); 

    // 3. 启动RPC服务节点，Run之后，进程进入阻塞状态，等待远程的RPC调用请求
    provider.Run();

    return 0;
}




