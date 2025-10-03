#pragma once

extern "C"
{
#ifndef THREADED
#define THREADED
#endif
#include <zookeeper/zookeeper.h>
}
#include <semaphore.h>
#include <string>

class ZkClient {
public:
    ZkClient();
    ~ZkClient();
    // 连接zk服务器
    void Start();

    // 在zk服务器上创建节点-znode
    void Create(const std::string& path, const std::string& data, int state = 0);
    // 根据参数指定的path节点，获取znode节点的值
    std::string GetData(const std::string& path);
private:
    // zk服务器的连接句柄
    zhandle_t* m_zhandle;
};