#pragma once

/*this file is the infra about RPC Frame*/

#include "mprpcconfig.h"

class MprpcApplication {
public:
    // Initialize the RPC framework
    static void Init(int argc, char **argv);
    
    static MprpcApplication& GetInstance();

    static MprpcConfig& GetConfig();

private:
    MprpcApplication() {}
    MprpcApplication(const MprpcApplication&) = delete;
    MprpcApplication(MprpcApplication&&) = delete;
    MprpcApplication& operator=(const MprpcApplication&) = delete;
    MprpcApplication& operator=(MprpcApplication&&) = delete;
private:
    // Store the configuration file path
    // 所有类共享这一个配置对象
    static MprpcConfig m_config;
};