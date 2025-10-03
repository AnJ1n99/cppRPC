/* these code is created to READ CONFIG */

#pragma once
#include <string>
#include <unordered_map>

class MprpcConfig {
public:
    // Load configuration 
    void LoadConfigFile(const char *config_file);
    // Query configuration item
    std::string Load(const std::string &key) const;
private:
    std::unordered_map<std::string, std::string> config_map;
    // 去掉字符串的字符串前后的空格
    static inline void Trim(std::string &src_buf);
};


