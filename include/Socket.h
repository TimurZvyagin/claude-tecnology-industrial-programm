#pragma once
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using Handle = SOCKET;
constexpr Handle invalidHandle = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
using Handle = int;
constexpr Handle invalidHandle = -1;
#endif

class Socket {
public:
    explicit Socket(Handle socket);
    ~Socket();
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    Socket(Socket&& other) noexcept;

    static void init();
    static Socket listenLocal(const std::string& address, int port);
    bool pending() const;
    Socket acceptLocal(std::string& ip) const;
    static Socket connectTo(const std::string& host, int port);
    void tunnel(const Socket& peer) const;
    int read(char* data, int size) const;
    void sendAll(const std::string& data) const;
    std::string readHead(std::string& extra) const;
private:
    Handle fd;
};
