#include "Socket.h"
#include <stdexcept>
#include <utility>
#ifndef _WIN32
#include <csignal>
#include <unistd.h>
#endif

void Socket::init() {
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data)) throw std::runtime_error("WSAStartup failed");
#else
    std::signal(SIGPIPE, SIG_IGN);
#endif
}

Socket::Socket(Handle socket) : fd(socket) {
    if (fd == invalidHandle) throw std::runtime_error("Socket unavailable");
#ifdef _WIN32
    DWORD timeout = 15000;
#else
    timeval timeout{15, 0};
#endif
    for (int option : {SO_RCVTIMEO, SO_SNDTIMEO})
        setsockopt(fd, SOL_SOCKET, option, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
}

Socket::Socket(Socket&& other) noexcept : fd(std::exchange(other.fd, invalidHandle)) {}

Socket::~Socket() {
    if (fd == invalidHandle) return;
#ifdef _WIN32
    closesocket(fd);
#else
    close(fd);
#endif
}

static bool localAddress(in_addr address) {
    const auto ip = ntohl(address.s_addr);
    return ip >> 24 == 127 || ip >> 24 == 10 || ip >> 16 == 0xc0a8 || ip >> 20 == 0xac1;
}

Socket Socket::listenLocal(const std::string& address, int port) {
    Socket listener(socket(AF_INET, SOCK_STREAM, 0));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(port));
    if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1 || !localAddress(addr.sin_addr))
        throw std::runtime_error("Use a local IPv4 address");
#ifndef _WIN32
    int reuse = 1;
    setsockopt(listener.fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif
    if (bind(listener.fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ||
        listen(listener.fd, SOMAXCONN))
        throw std::runtime_error("Cannot listen on " + address + ":" + std::to_string(port));
    return listener;
}

Socket Socket::acceptLocal(std::string& ip) const {
    sockaddr_in addr{};
    socklen_t size = sizeof(addr);
    Socket client(accept(fd, reinterpret_cast<sockaddr*>(&addr), &size));
    if (!localAddress(addr.sin_addr)) throw std::runtime_error("Local clients only");
    char buffer[INET_ADDRSTRLEN];
    ip = inet_ntop(AF_INET, &addr.sin_addr, buffer, sizeof(buffer));
    return client;
}

int Socket::read(char* data, int size) const {
    const int count = recv(fd, data, size, 0);
    if (count < 0) throw std::runtime_error("Receive failed or timed out");
    return count;
}

void Socket::sendAll(const std::string& data) const {
    size_t offset = 0;
    while (offset < data.size()) {
        const int n = send(fd, data.data() + offset, static_cast<int>(data.size() - offset), 0);
        if (n <= 0) throw std::runtime_error("Send failed");
        offset += n;
    }
}

std::string Socket::readHead(std::string& extra) const {
    std::string data;
    char block[4096];
    while (true) {
        const int count = read(block, sizeof(block));
        if (!count) throw std::runtime_error("Incomplete HTTP headers");
        data.append(block, count);
        const auto end = data.find("\r\n\r\n");
        if (end != std::string::npos) {
            extra = data.substr(end + 4);
            return data.substr(0, end);
        }
        if (data.size() >= 32768) throw std::runtime_error("Headers too large");
    }
}
