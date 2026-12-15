#include "ClientSession.h"
#include <stdexcept>

ClientSession::ClientSession(const Socket& socket, const std::string& ip, Cache& cache)
    : client(socket), ip(ip), cache(cache) {}

void ClientSession::reply(int status, const std::string& reason, const std::string& text) {
    client.sendAll("HTTP/1.1 " + std::to_string(status) + " " + reason +
                   "\r\nContent-Type: text/plain; charset=utf-8\r\nConnection: close\r\nContent-Length: " +
                   std::to_string(text.size()) + "\r\n\r\n" + text);
}

void ClientSession::handle() {
    HttpRequest request;
    std::string extra;
    try {
        request = HttpRequest::parse(client.readHead(extra));
        if (request.method != "CONNECT") request.readBody(client, std::move(extra));
    } catch (const std::exception&) {
        reply(400, "Bad Request", "Invalid HTTP request");
        return;
    }

    bool sent = false;
    try {
        if (request.method == "CONNECT") {
            if (request.port != 443 && request.port != 8443) {
                reply(403, "Forbidden", "CONNECT supports 443 and 8443");
                return;
            }
            auto peer = Socket::connectTo(request.host, request.port);
            client.sendAll("HTTP/1.1 200 Connection Established\r\n\r\n");
            sent = true;
            if (!extra.empty()) peer.sendAll(extra);
            client.tunnel(peer);
            return;
        }

        const auto key = request.cacheKey();
        auto hit = cache.find(key);
        auto response = hit ? std::move(*hit) : upstream.fetch(request);
        if (!hit) {
            if (request.method != "GET" && request.method != "HEAD" && response.status < 400)
                cache.clear();
            cache.save(key, response);
        }
        response.cacheStatus = hit ? "HIT" : (key.empty() ? "BYPASS" : "MISS");
        sent = true;
        client.sendAll(response.toString());
    } catch (const std::exception&) {
        if (!sent) reply(502, "Bad Gateway", "Upstream unavailable");
    }
}
