#include "Http.h"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <sstream>
#include <stdexcept>

namespace {
constexpr size_t bodyLimit = 16 * 1024 * 1024;

size_t number(const std::string& value, int base = 10) {
    size_t result{};
    const char* end = value.data() + value.size();
    auto parsed = std::from_chars(value.data(), end, result, base);
    if (parsed.ec != std::errc{} || parsed.ptr != end)
        throw std::runtime_error("Invalid number");
    return result;
}

void receive(const Socket& socket, std::string& data, size_t required) {
    if (required > bodyLimit) throw std::runtime_error("Body too large");
    char buffer[16384];
    while (data.size() < required) {
        int n = socket.read(buffer, sizeof(buffer));
        if (!n) throw std::runtime_error("Incomplete body");
        data.append(buffer, n);
    }
}

// Decode chunks so the client gets one unambiguous Content-Length.
std::string decodeChunks(const Socket& socket, std::string data) {
    std::string body;
    size_t pos = 0;
    while (true) {
        if (pos >= 16384) {
            data.erase(0, pos);
            pos = 0;
        }
        while (data.find("\r\n", pos) == std::string::npos) {
            if (data.size() - pos > 8192) throw std::runtime_error("Invalid chunk");
            receive(socket, data, data.size() + 1);
        }
        const auto end = data.find("\r\n", pos);
        const auto line = data.substr(pos, end - pos);
        const auto size = number(line.substr(0, line.find(';')), 16);
        pos = end + 2;
        if (size == 0) {
            // A final empty line ends the message, including any trailers.
            while (true) {
                receive(socket, data, pos + 2);
                if (data.compare(pos, 2, "\r\n") == 0) return body;
                auto tail = data.find("\r\n\r\n", pos);
                if (tail != std::string::npos) return body;
                if (data.size() - pos > 32768) throw std::runtime_error("Trailers too large");
                receive(socket, data, data.size() + 1);
            }
        }
        if (size > bodyLimit - body.size()) throw std::runtime_error("Body too large");
        receive(socket, data, pos + size + 2);
        if (data.compare(pos + size, 2, "\r\n") != 0) throw std::runtime_error("Invalid chunk end");
        body.append(data, pos, size);
        pos += size + 2;
    }
}
}

std::string lower(std::string text) {
    for (char& ch : text) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return text;
}

std::string trim(const std::string& text) {
    auto start = text.find_first_not_of(" \t\r");
    if (start == std::string::npos) return {};
    return text.substr(start, text.find_last_not_of(" \t\r") - start + 1);
}

std::string HttpMessage::getHeader(const std::string& name) const {
    std::string value;
    for (const auto& h : headers) {
        if (h.first != name) continue;
        if (!value.empty()) value += ", ";
        value += h.second;
    }
    return value;
}

bool HttpMessage::has(const std::string& name) const {
    return std::any_of(headers.begin(), headers.end(), [&](const auto& h) { return h.first == name; });
}

void HttpMessage::parseHeaders(const std::string& head) {
    std::istringstream input(head);
    std::string line;
    std::getline(input, line);
    while (std::getline(input, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        auto colon = line.find(':');
        if (!colon || colon == std::string::npos || line.find_first_of(" \t") < colon ||
            line.find_first_of("\r\0", 0, 2) != std::string::npos)
            throw std::runtime_error("Invalid header");
        auto key = lower(line.substr(0, colon));
        if ((key == "host" || key == "content-length" || key == "transfer-encoding") && has(key))
            throw std::runtime_error("Duplicate header");
        headers.emplace_back(key, trim(line.substr(colon + 1)));
    }
    if (has("transfer-encoding") && has("content-length"))
        throw std::runtime_error("Conflicting body lengths");
}

std::string HttpMessage::forwardedHeaders() const {
    std::istringstream connection(lower(getHeader("connection")));
    std::vector<std::string> skip = {"host", "connection", "proxy-connection", "keep-alive",
        "transfer-encoding", "content-length", "te", "trailer", "upgrade", "expect",
        "proxy-authorization", "proxy-authenticate", "x-cache"};
    std::string token, result;
    while (std::getline(connection, token, ',')) skip.push_back(trim(token));
    for (const auto& [key, value] : headers)
        if (std::find(skip.begin(), skip.end(), key) == skip.end())
            result += key + ": " + value + "\r\n";
    return result + "Connection: close\r\n";
}

HttpRequest HttpRequest::parse(const std::string& head) {
    HttpRequest req;
    req.parseHeaders(head);
    std::istringstream line(head.substr(0, head.find("\r\n")));
    std::string target, version, extra;
    if (!(line >> req.method >> target >> version) || (line >> extra) ||
        (version != "HTTP/1.1" && version != "HTTP/1.0") ||
        target.find_first_of("\\#\0", 0, 3) != std::string::npos)
        throw std::runtime_error("Invalid request line");

    std::string address;
    if (req.method == "CONNECT") {
        address = target;
        req.port = 443;
    } else if (lower(target.substr(0, 7)) == "http://") {
        auto slash = target.find_first_of("/?", 7);
        address = target.substr(7, slash - 7);
        req.path = slash == std::string::npos ? "/" : target.substr(slash);
        if (req.path.front() == '?') req.path.insert(0, "/");
    } else if (target.front() == '/') {
        address = req.getHeader("host");
        req.path = target;
    } else {
        throw std::runtime_error("Expected http:// URL");
    }

    auto colon = address.find(':');
    req.host = lower(address.substr(0, colon));
    if (!req.host.empty() && req.host.back() == '.') req.host.pop_back();
    if (req.host.empty() || req.host.back() == '.' ||
        req.host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-_") != std::string::npos)
        throw std::runtime_error("Invalid host");
    if (colon != std::string::npos) {
        auto port = number(address.substr(colon + 1));
        if (!port || port > 65535) throw std::runtime_error("Invalid port");
        req.port = static_cast<int>(port);
    }
    req.authority = req.host;
    if (req.port != (req.method == "CONNECT" ? 443 : 80))
        req.authority += ":" + std::to_string(req.port);
    req.url = (req.method == "CONNECT" ? "https://" : "http://") + req.authority + req.path;
    return req;
}

void HttpRequest::readBody(const Socket& socket, std::string extra) {
    if (has("transfer-encoding")) throw std::runtime_error("Unsupported request encoding");
    const size_t length = has("content-length") ? number(getHeader("content-length")) : 0;
    if (length && lower(getHeader("expect")) == "100-continue")
        socket.sendAll("HTTP/1.1 100 Continue\r\n\r\n");
    receive(socket, extra, length);
    extra.resize(length);
    body = std::move(extra);
}

std::string HttpRequest::toString() const {
    auto head = method + " " + path + " HTTP/1.1\r\nHost: " + authority + "\r\nVia: 1.1 CacheProxy\r\n" + forwardedHeaders();
    if (has("content-length")) head += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    return head + "\r\n" + body;
}

HttpResponse HttpResponse::read(const Socket& socket, bool headOnly) {
    HttpResponse response;
    std::string data;
    const auto head = socket.readHead(data);
    response.statusLine = head.substr(0, head.find("\r\n"));
    std::istringstream line(response.statusLine);
    std::string version;
    if (!(line >> version >> response.status) || version.rfind("HTTP/", 0) != 0 ||
        response.status < 200 || response.status > 599) throw std::runtime_error("Invalid response");
    response.parseHeaders(head);
    if (headOnly || response.status == 204 || response.status == 304) return response;

    if (response.has("transfer-encoding")) {
        if (lower(response.getHeader("transfer-encoding")) != "chunked")
            throw std::runtime_error("Unsupported response encoding");
        response.body = decodeChunks(socket, std::move(data));
    } else if (response.has("content-length")) {
        const auto length = number(response.getHeader("content-length"));
        receive(socket, data, length);
        data.resize(length);
        response.body = std::move(data);
    } else {
        char block[16384];
        while (int n = socket.read(block, sizeof(block))) {
            data.append(block, n);
            if (data.size() > bodyLimit) throw std::runtime_error("Body too large");
        }
        response.body = std::move(data);
    }
    return response;
}

std::string HttpResponse::toString() const {
    std::string head = statusLine + "\r\n" + forwardedHeaders();
    if (!cacheStatus.empty()) head += "X-Cache: " + cacheStatus + "\r\n";
    if (status != 204 && status != 304) {
        auto length = has("content-length") ? getHeader("content-length") : std::to_string(body.size());
        head += "Content-Length: " + length + "\r\n";
    }
    return head + "\r\n" + body;
}
