#pragma once
#include "Socket.h"
#include <vector>
#include <utility>

std::string lower(std::string text);
std::string trim(const std::string& text);

struct HttpMessage {
    std::vector<std::pair<std::string, std::string>> headers;
    std::string body;
    std::string getHeader(const std::string& name) const;
    bool has(const std::string& name) const;
    virtual std::string toString() const = 0;
    virtual ~HttpMessage() = default;
protected:
    void parseHeaders(const std::string& head);
    std::string forwardedHeaders() const;
};

struct HttpRequest : HttpMessage {
    std::string method, host, path, url, authority;
    int port = 80;
    std::string cacheKey() const;
    static HttpRequest parse(const std::string& head);
    void readBody(const Socket& socket, std::string extra);
    std::string toString() const override;
};

struct HttpResponse : HttpMessage {
    int status = 0;
    std::string statusLine, cacheStatus;
    int freshSeconds() const;
    static HttpResponse read(const Socket& socket, bool headOnly);
    std::string toString() const override;
};
