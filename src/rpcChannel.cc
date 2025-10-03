#include "../include/rpcChannel.h"
#include "../include/rpcheader.pb.h"
#include "../include/zookeeperutil.h"

#include <google/protobuf/descriptor.h>
#include <google/protobuf/service.h>
#include <google/protobuf/message.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

/*
将服务名方法名进行组装，并用protobuf提供的序列化方法序列化，
然后通过服务名方法名查找ZooKeeper服务器上提供该服务方法的RpcServer的地址信息，然后返回。
接着再将请求的服务方法及其参数组装并序列化，向RpcServer发起tcp连接请求，连接建立后将序列化的数据发送给RpcServer，
然后再等待接收来自RpcServer的返回消息体
*/

void CallMethod(const google::protobuf::MethodDescriptor *method,
                google::protobuf::RpcController *controller,
                const google::protobuf::Message *request,
                google::protobuf::Message *response,
                google::protobuf::Closure *done) 
{
    /* header_size + service_name method_name args_size + args */

    // Gets the service to which this method belongs.  
    const google::protobuf::ServiceDescriptor *sd = method->service();
    std::string serviceName = sd->name();
    std::string methodName = method->name();

    // 获取参数的序列化字符串长度
    uint32_t argsSize = 0;
    std::string argsStr;
    if (request->SerializeToString(&argsStr)) {
        argsSize = argsStr.size();
    } else {
        // 序列化失败
        controller->SetFailed("request SerializeToString error!");
        return;
    }

    // 定义rpc的请求header
    mprpc::RpcHeader rpcHeader;
    rpcHeader.set_service_name(serviceName);
    rpcHeader.set_method_name(methodName);
    rpcHeader.set_args_size(argsSize);

    uint32_t header_size = 0;
    std::string rpc_header_str;
    if (rpcHeader.SerializeToString(&rpc_header_str)) {
      header_size = rpc_header_str.size();
    } else {
      controller->SetFailed("serialize rpc header error!");
      return;
    }

    // 组织待发送的rpc请求的字符串
    std::string send_rpc_str;
    send_rpc_str.insert(0, std::string((char *)&header_size, 4)); // header_size
    send_rpc_str += rpc_header_str;                               // rpcheader
    send_rpc_str += argsStr;                                     // args

    // 使用tcp编程，完成rpc方法的远程调用
    int clientfd = socket(AF_INET, SOCK_STREAM, 0);
    if (clientfd == -1) {
      char errtxt[512] = {0};
      sprintf(errtxt, "create socket error! errno:%d", errno);
      controller->SetFailed("create socket error!");
      return;
    }

    // 读取配置文件rpcserver的信息
    // std::string ip =  MprpcApplication::GetInstance().GetConfig().Load("rpcserverip"); uint16_t
    // port = atoi(MprpcApplication::GetInstance().GetConfig().Load("rpcserverport").c_str());
    // rpc调用方想调用service_name的method_name服务，需要查询zk上该服务所在的host信息

    ZkClient zkCli;
    zkCli.Start();

    //  /UserServiceRpc/Login
    std::string method_path = "/" + serviceName + "/" + methodName;
    // 127.0.0.1:8000
    std::string host_data = zkCli.GetData(method_path.c_str());
    if (host_data == "") {
      controller->SetFailed(method_path + " is not exist!");
      return;
    }

    int idx = host_data.find(":");
    if (idx == -1) {
      controller->SetFailed(method_path + " address is invalid!");
      return;
    }
	std::string ip = host_data.substr(0, idx);
    uint16_t port = atoi(host_data.substr(idx + 1, host_data.size() - idx).c_str());

	 // 连接rpc服务节点
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = inet_addr(ip.c_str());

	// 连接
	if (connect(clientfd, (struct sockaddr*)&server_addr, sizeof(server_addr) == -1) ){
    	close(clientfd);
    	char errtxt[512] = {0};
    	sprintf(errtxt, "connect error! errno:%d", errno);
    	controller->SetFailed(errtxt);
    	return;
	}

    // 发送rpc请求
    if (-1 == send(clientfd, send_rpc_str.c_str(), send_rpc_str.size(), 0)) {
	  	close(clientfd);
        char errtxt[512] = {0};
        sprintf(errtxt, "send error! errno:%d", errno);
      	controller->SetFailed(errtxt);
      	return;
    }

    // 接收rpc请求的响应值
    char recv_buf[1024] = {0};
    int recv_size = 0;
    if (-1 == (recv_size = recv(clientfd, recv_buf, 1024, 0))) {
      	close(clientfd);
      	char errtxt[512] = {0};
      	sprintf(errtxt, "recv error! errno:%d", errno);
      	controller->SetFailed(errtxt);
      	return;
    }

    // 反序列化rpc调用的响应数据
    // std::string response_str(recv_buf, 0, recv_size); //
    // bug出现问题，recv_buf中遇到\0后面的数据就存不下来了，导致反序列化失败 if
    // (!response->ParseFromString(response_str))
    if (!response->ParseFromArray(recv_buf, recv_size)) {
     	close(clientfd);
      	char errtxt[512] = {0};
      	sprintf(errtxt, "parse error! response_str:%s", recv_buf);
     	controller->SetFailed(errtxt);
      	return;
    }
    close(clientfd);
}