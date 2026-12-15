#pragma once
#include "Config.h"
#include "Socket.h"
#include "Cache.h"

class ProxyServer {
public:
    explicit ProxyServer(const Config& config);
    void start();
private:
    Config config;
    Cache cache;
};
