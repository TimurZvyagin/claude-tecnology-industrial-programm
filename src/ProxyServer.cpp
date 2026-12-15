#include "ProxyServer.h"
#include "ClientSession.h"
#include <algorithm>
#include <chrono>
#include <future>
#include <iostream>
#include <vector>

ProxyServer::ProxyServer(const Config& config)
    : config(config), cache(config.cacheSizeMb), filter(config.rulesFile) {}

void ProxyServer::start() {
    auto listener = Socket::listenLocal(config.bind, config.port);
    std::cout << "CacheProxy " << config.bind << ":" << config.port << std::endl;
    std::cout << "Commands: stats | clear | reload | quit" << std::endl;
    auto worker = std::async(std::launch::async, [&] { serve(listener); });
    std::string command;
    while (std::getline(std::cin, command)) {
        try {
            command = lower(trim(command));
            if (command == "quit") {
                stop();
                break;
            } else if (command == "stats") {
                std::cout << logger.stats() << std::endl;
            } else if (command == "clear") {
                cache.clear();
                std::cout << "Cache cleared" << std::endl;
            } else if (command == "reload") {
                filter.reload();
                std::cout << "Rules reloaded" << std::endl;
            } else {
                std::cout << "Commands: stats | clear | reload | quit" << std::endl;
            }
        } catch (const std::exception& error) {
            std::cerr << error.what() << std::endl;
        }
    }
    worker.get();
}

void ProxyServer::stop() {
    stopping = true;
}

void ProxyServer::serve(const Socket& listener) {
    std::vector<std::future<void>> sessions;
    while (!stopping) {
        if (!listener.pending()) continue;
        try {
            std::string ip;
            auto client = listener.acceptLocal(ip);
            sessions.erase(std::remove_if(sessions.begin(), sessions.end(), [](auto& job) {
                return job.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
            }), sessions.end());
            if (sessions.size() >= 96) {
                logger.write(ip, "-", 503, "BUSY");
                client.sendAll("HTTP/1.1 503 Busy\r\nConnection: close\r\n\r\n");
                continue;
            }
            sessions.push_back(std::async(std::launch::async, [this, connection = std::move(client), ip]() mutable {
                auto socket = std::move(connection);
                try {
                    ClientSession session(socket, ip, cache, filter, logger);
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
