#pragma once
#include "UpstreamClient.h"
#include "Cache.h"
#include "Logger.h"
#include "UrlFilter.h"

class ClientSession {
public:
    ClientSession(const Socket& socket, const std::string& ip, Cache& cache,
                  const UrlFilter& filter, Logger& logger);
    void handle();
private:
    const Socket& client;
    std::string ip;
    Cache& cache;
    const UrlFilter& filter;
    Logger& logger;
    UpstreamClient upstream;
    void reply(int status, const std::string& reason, const std::string& text);
};
