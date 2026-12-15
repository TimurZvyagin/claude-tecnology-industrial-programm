#pragma once
#include "Http.h"
#include <chrono>
#include <list>
#include <mutex>
#include <optional>
#include <unordered_map>

struct CacheEntry {
    HttpResponse response;
    std::chrono::steady_clock::time_point stored, expires;
    size_t bytes;
    std::list<std::string>::iterator position;
};

class Cache {
public:
    explicit Cache(int megabytes);
    std::optional<HttpResponse> find(const std::string& key);
    void save(const std::string& key, const HttpResponse& response);
    void clear();
private:
    std::mutex mutex;
    size_t limit, used = 0;
    std::list<std::string> order;
    std::unordered_map<std::string, CacheEntry> entries;
    void remove(const std::string& key);
};
