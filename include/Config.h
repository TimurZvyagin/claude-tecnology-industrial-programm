#pragma once
#include <string>

struct Config {
    std::string bind = "127.0.0.1";
    int port = 8080;
    static Config load(const std::string& path);
};
