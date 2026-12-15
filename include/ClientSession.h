#pragma once
#include "Socket.h"

class ClientSession {
public:
    ClientSession(const Socket& socket, const std::string& ip);
    void handle();
private:
    const Socket& client;
    std::string ip;
    void reply(int status, const std::string& reason, const std::string& text);
};
