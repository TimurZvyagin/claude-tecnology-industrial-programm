#include "ClientSession.h"
#include <iostream>

ClientSession::ClientSession(const Socket& socket, const std::string& ip)
    : client(socket), ip(ip) {}

void ClientSession::reply(int status, const std::string& reason, const std::string& text) {
    client.sendAll("HTTP/1.1 " + std::to_string(status) + " " + reason +
                   "\r\nContent-Type: text/plain; charset=utf-8\r\nConnection: close\r\nContent-Length: " +
                   std::to_string(text.size()) + "\r\n\r\n" + text);
}

void ClientSession::handle() {
    std::string extra;
    const auto request = client.readHead(extra);
    std::cout << ip << " " << request.substr(0, request.find("\r\n")) << std::endl;
    reply(200, "OK", "CacheProxy is ready\n");
}
