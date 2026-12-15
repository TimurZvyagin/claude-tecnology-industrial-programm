#include "Config.h"
#include <fstream>
#include <stdexcept>

Config Config::load(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);

    Config config;
    std::string line;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const auto pos = line.find('=');
        if (pos == std::string::npos) throw std::runtime_error("Expected key=value");
        const auto key = line.substr(0, pos);
        const auto value = line.substr(pos + 1);
        if (key == "bind") {
            config.bind = value;
        } else if (key == "rulesFile") {
            config.rulesFile = value;
        } else if (key == "cacheSizeMb") {
            size_t end;
            config.cacheSizeMb = std::stoi(value, &end);
            if (end != value.size() || config.cacheSizeMb < 1 || config.cacheSizeMb > 1024)
                throw std::runtime_error("Invalid cacheSizeMb");
        } else if (key == "port") {
            size_t end;
            config.port = std::stoi(value, &end);
            if (end != value.size() || config.port < 1 || config.port > 65535)
                throw std::runtime_error("Invalid port");
        } else {
            throw std::runtime_error("Unknown setting: " + key);
        }
    }
    return config;
}
