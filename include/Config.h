#pragma once
#include <string>

struct Config {
    std::string bind = "127.0.0.1";
    int port = 8080;
    int cacheSizeMb = 32;
    std::string rulesFile = "rules.txt";
    static Config load(const std::string& path);
};
