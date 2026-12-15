#pragma once
#include "UpstreamClient.h"
#include "Cache.h"

class ClientSession {
public:
    ClientSession(const Socket& socket, const std::string& ip, Cache& cache);
    void handle();
private:
    const Socket& client;
    std::string ip;
    Cache& cache;
    UpstreamClient upstream;
    void reply(int status, const std::string& reason, const std::string& text);
};
