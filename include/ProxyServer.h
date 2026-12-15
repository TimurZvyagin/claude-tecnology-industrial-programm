#pragma once
#include "Config.h"
#include "Socket.h"
#include "Cache.h"
#include "Logger.h"
#include "UrlFilter.h"
#include <atomic>

class ProxyServer {
public:
    explicit ProxyServer(const Config& config);
    void start();
    void stop();
private:
    Config config;
    Cache cache;
    UrlFilter filter;
    Logger logger;
    std::atomic<bool> stopping{false};
    void serve(const Socket& listener);
};
