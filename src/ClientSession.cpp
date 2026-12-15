#include "ClientSession.h"
#include <stdexcept>

ClientSession::ClientSession(const Socket& socket, const std::string& ip, Cache& cache,
                             const UrlFilter& filter, Logger& logger)
    : client(socket), ip(ip), cache(cache), filter(filter), logger(logger) {}

void ClientSession::reply(int status, const std::string& reason, const std::string& text) {
    client.sendAll("HTTP/1.1 " + std::to_string(status) + " " + reason +
                   "\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\nContent-Length: " +
                   std::to_string(text.size()) + "\r\n\r\n" + text);
}

void ClientSession::handle() {
    HttpRequest request;
    std::string extra;
    try {
        request = HttpRequest::parse(client.readHead(extra));
        if (!filter.isAllowed(request) ||
            (request.method == "CONNECT" && request.port != 443 && request.port != 8443)) {
            logger.write(ip, request.url, 403, "BLOCK");
            reply(403, "Forbidden", "<h1>Сайт заблокирован</h1>");
            return;
        }
        if (request.has("via") && lower(request.getHeader("via")).find("cacheproxy") != std::string::npos) {
            logger.write(ip, request.url, 508, "LOOP");
            reply(508, "Loop Detected", "Proxy loop");
            return;
        }
        if (request.method != "CONNECT") request.readBody(client, std::move(extra));
    } catch (const std::exception&) {
        logger.write(ip, request.url.empty() ? "-" : request.url, 400, "ERROR");
        reply(400, "Bad Request", "Invalid HTTP request");
        return;
    }

    bool sent = false;
    try {
        if (request.method == "CONNECT") {
            auto peer = Socket::connectTo(request.host, request.port);
            client.sendAll("HTTP/1.1 200 Connection Established\r\n\r\n");
            sent = true;
            logger.write(ip, request.url, 200, "TUNNEL");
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
        logger.write(ip, request.url, response.status, response.cacheStatus);
        sent = true;
        client.sendAll(response.toString());
    } catch (const std::exception&) {
        if (!sent) {
            logger.write(ip, request.url, 502, "ERROR");
            reply(502, "Bad Gateway", "Upstream unavailable or invalid response");
        }
    }
}
