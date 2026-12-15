#include "ProxyServer.h"
#include "ClientSession.h"
#include <algorithm>
#include <chrono>
#include <future>
#include <iostream>
#include <vector>

ProxyServer::ProxyServer(const Config& config) : config(config), cache(config.cacheSizeMb) {}

void ProxyServer::start() {
    auto listener = Socket::listenLocal(config.bind, config.port);
    std::cout << "CacheProxy " << config.bind << ":" << config.port << std::endl;
    std::vector<std::future<void>> sessions;
    while (true) {
        try {
            std::string ip;
            auto client = listener.acceptLocal(ip);
            sessions.erase(std::remove_if(sessions.begin(), sessions.end(), [](auto& job) {
                return job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
            }), sessions.end());
            if (sessions.size() >= 96) {
                client.sendAll("HTTP/1.1 503 Busy\r\nConnection: close\r\n\r\n");
                continue;
            }
            sessions.push_back(std::async(std::launch::async, [this, connection = std::move(client), ip]() mutable {
                auto socket = std::move(connection);
                try {
                    ClientSession session(socket, ip, cache);
                    session.handle();
                } catch (const std::exception& error) {
                    std::cerr << error.what() << std::endl;
                }
            }));
        } catch (const std::exception& error) {
            std::cerr << error.what() << std::endl;
        }
    }
}
