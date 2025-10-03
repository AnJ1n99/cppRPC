#include "../include/mprpcconfig.h"

#include <cctype>
#include <fstream>
#include <iostream>
#include <string>
#include <algorithm>

void MprpcConfig::LoadConfigFile(const char *config_file) {
    std::ifstream pf(config_file);
    if (!pf.is_open()) {
        std::cout << config_file << " file is not exist!" << std::endl;
        exit(EXIT_FAILURE);
    }

    // 1.注释   2.正确的配置项 =    3.去掉开头的多余的空格 
    std::string line;
    while (std::getline(pf, line)) {
        Trim(line);

        // 如果是#开头的注释行，跳过
        if (line.empty() || line[0] == '#') continue;

        // 查找对应键值的分隔符'='
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;

        std::string key   = line.substr(0, pos);
        std::string value = line.substr(pos + 1);
        Trim(key);
        Trim(value);

        if (!key.empty()) {
            config_map[key] = value;
        }
    }
}

std::string MprpcConfig::Load(const std::string &key) const{
    auto it = config_map.find(key);
    if (it == config_map.end()) 
        return "";
    return it->second;
}

inline void MprpcConfig::Trim(std::string &src_buf) {
    auto not_space = [](unsigned char c) {
        return !std::isspace(c);
    };

    // 去除空格
    src_buf.erase(src_buf.begin(), std::find_if(src_buf.begin(), src_buf.end(), not_space));
    src_buf.erase(std::find_if(src_buf.rbegin(), src_buf.rend(), not_space).base(), src_buf.end());
}
