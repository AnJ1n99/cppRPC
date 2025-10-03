#include "../include/mprpcapplication.h"

#include <boost/program_options/options_description.hpp>
#include <boost/program_options/variables_map.hpp>
#include <cstdlib>
#include <iostream>
#include <boost/program_options.hpp>

namespace po = boost::program_options;

/* 全局配置对象 */
MprpcConfig MprpcApplication::m_config;

/* 初始化函数，用于解析命令行参数并加载配置文件 */
void MprpcApplication::Init(int argc, char **argv) {
    // Define command line options
    po::options_description desc("format: command -i <configfile>");
    desc.add_options()("i", po::value<std::string>(), "config file");

    po::variables_map vm;
    po::store(po::parse_command_line(argc, argv, desc), vm);

    if (!vm.count("i")) {
        std::cout << desc << std::endl;
        exit(EXIT_FAILURE);
    }

    // Load the configuration file
    m_config.LoadConfigFile(vm["i"].as<std::string>().c_str());
}

MprpcApplication& MprpcApplication::GetInstance() {
    static MprpcApplication app;
    return app;
}

MprpcConfig& MprpcApplication::GetConfig() {
    return m_config;
}