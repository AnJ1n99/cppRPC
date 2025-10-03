#include "../include/logger.h"
#include "../include/zookeeperutil.h"
#include "../include/mprpcapplication.h"
#include "../include/logger.h"
#include <cstdlib>
#include <semaphore.h>

void globalWatcher(zhandle_t* zh, int type, int state, 
                   const char *path, void *watcherCtx)
{
    if (type == ZOO_SESSION_EVENT) {
        // 回调的消息类型是和会话相关的消息类型
        if (state == ZOO_CONNECTED_STATE) {
            // zkclient 和 zkserver 连接成功
            sem_t* sem = (sem_t*)zoo_get_context(zh);
            sem_post(sem);
        }
    }
}

ZkClient::ZkClient() : m_zhandle(nullptr) {}

ZkClient::~ZkClient() {
    if (m_zhandle != nullptr) 
        zookeeper_close(m_zhandle);
}

// this function is used to connect to the zookeeper server
void ZkClient::Start() {
    std::string host = MprpcApplication::GetInstance().GetConfig().Load("zookeeperip");
    std::string port = MprpcApplication::GetInstance().GetConfig().Load("zookeeperport");
    std::string connstr = host + ":" + port;

    /*
        zookeeper_mt：多线程版本
        zookeeper的API客户端程序提供了三个线程
        API调用线程
        网络I/O线程  pthread_create  poll
        watcher回调线程 pthread_create
    */
    m_zhandle = zookeeper_init(connstr.c_str(), globalWatcher, 3000, nullptr, nullptr, 0);
    // 这个返回值不代表连接成功还是不成功
    if (m_zhandle == nullptr) {
        LOG_ERR("zookeeper_init error!");
        exit(EXIT_FAILURE);
    }

    // 创建信号量，初始值为0
    sem_t sem;
    sem_init(&sem, 0, 0);
    // 给这个句柄增加一下额外的信息
    zoo_set_context(m_zhandle, &sem);
    // 阻塞等待信号量
    sem_wait(&sem);
    LOG_INFO("zookeeper_init success!");
}

// this function is used to create a node in the zookeeper server
void ZkClient::Create(const std::string& path, const std::string& data, int state) {
    /*
        path :  /UserService
        data :
        datalen : strlen(data)
        state : 0  永久节点
                ZOO_EPHEMERAL 临时节点
                ZOO_SEQUENCE  顺序节点
                ZOO_EPHEMERAL | ZOO_SEQUENCE 临时且顺序节点
    */
    
    // 检查节点是否已存在 - 使用同步方式
    // 由于 zoo_exists 可能有链接问题，我们直接尝试创建节点
    // 如果节点已存在，创建会失败，我们可以忽略这个错误        
   
    // 创建znode节点 -zookeeper会分配路径缓冲区
    int flag = zoo_exists(m_zhandle, path.c_str(), 0, nullptr);
    if (flag == ZNONODE) {
      std::vector<char> buffer(256); // 动态缓冲避免溢出
      int bufferlen = static_cast<int>(buffer.size());
      flag = zoo_create(m_zhandle, path.c_str(), data.data(),
                        static_cast<int>(data.size()), &ZOO_OPEN_ACL_UNSAFE,
                        state, buffer.data(), bufferlen);
      if (flag == ZOK) {
        LOG_INFO("znode create success: %s", path.c_str());
      } else {
        LOG_ERR("znode create error: %s", path.c_str());
        exit(EXIT_FAILURE);
      }
    }
}

// 根据指定的path，获取znode节点的值
std::string ZkClient::GetData(const std::string& path)
{
    std::string buffer;
	if (zoo_get(m_zhandle, path.c_str(), 0, 
                        &buffer[0], nullptr, nullptr) == ZOK)
    {
        LOG_ERR("get znode error: %s", path.c_str());
		return "";
	}
	return buffer;
}