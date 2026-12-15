#include "ProxyServer.h"
#include <iostream>

int main() {
    try {
        Socket::init();
        ProxyServer server(Config::load("proxy.conf"));
        server.start();
    } catch (const std::exception& error) {
        std::cerr << "CacheProxy: " << error.what() << std::endl;
        return 1;
    }
}
