#pragma once
#include "Config.h"
#include "Socket.h"

class ProxyServer {
public:
    explicit ProxyServer(const Config& config);
    void start();
private:
    Config config;
};
