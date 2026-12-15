#include "Cache.h"
#include <charconv>
#include <sstream>

using Clock = std::chrono::steady_clock;

Cache::Cache(int megabytes) : limit(size_t(megabytes) * 1024 * 1024) {}

static int secondsValue(const std::string& value) {
    int n = 0;
    const auto end = value.data() + value.size();
    auto parsed = std::from_chars(value.data(), end, n);
    if (parsed.ec != std::errc{} || parsed.ptr != end || n < 0) return -1;
    return n;
}

int HttpResponse::freshSeconds() const {
    if (status != 200 || has("set-cookie") || getHeader("vary").find('*') != std::string::npos)
        return 0;
    int maxAge = -1, sharedAge = -1;
    std::istringstream directives(lower(getHeader("cache-control")));
    std::string item;
    while (std::getline(directives, item, ',')) {
        auto eq = item.find('=');
        auto name = trim(item.substr(0, eq));
        if (name == "no-store" || name == "no-cache" || name == "private") return 0;
        if (name == "max-age" || name == "s-maxage") {
            int& target = name == "max-age" ? maxAge : sharedAge;
            if (target >= 0 || eq == std::string::npos) return 0;
            target = secondsValue(trim(item.substr(eq + 1)));
            if (target < 0) return 0;
        }
    }
    int age = has("age") ? secondsValue(getHeader("age")) : 0;
    int ttl = sharedAge >= 0 ? sharedAge : maxAge;
    return age >= 0 && ttl > age ? ttl - age : 0;
}

std::string HttpRequest::cacheKey() const {
    if (method != "GET" || !body.empty() || has("cookie") || has("authorization") ||
        has("range") || has("pragma") || has("cache-control")) return {};
    for (const auto& h : headers)
        if (h.first.rfind("if-", 0) == 0) return {};
    // Include every forwarded request header to separate variants such as Accept-Encoding.
    return toString();
}

void Cache::remove(const std::string& key) {
    auto it = entries.find(key);
    if (it == entries.end()) return;
    used -= it->second.bytes;
    order.erase(it->second.position);
    entries.erase(it);
}

std::optional<HttpResponse> Cache::find(const std::string& key) {
    if (key.empty()) return {};
    std::lock_guard<std::mutex> lock(mutex);
    auto it = entries.find(key);
    if (it == entries.end()) return {};
    auto now = Clock::now();
    auto& entry = it->second;
    if (now >= entry.expires) {
        remove(key);
        return {};
    }
    order.splice(order.begin(), order, entry.position);
    auto result = entry.response;
    auto age = std::chrono::duration_cast<std::chrono::seconds>(now - entry.stored).count();
    for (auto& h : result.headers) {
        if (h.first == "age") {
            h.second = std::to_string(age + secondsValue(h.second));
            return result;
        }
    }
    result.headers.emplace_back("age", std::to_string(age));
    return result;
}

void Cache::save(const std::string& key, const HttpResponse& response) {
    if (key.empty()) return;
    int ttl = response.freshSeconds();
    if (!ttl) return;
    size_t bytes = response.toString().size() + 2 * key.size();
    if (bytes > limit) return;

    std::lock_guard<std::mutex> lock(mutex);
    remove(key);
    while (used + bytes > limit) remove(order.back());
    order.push_front(key);
    auto now = Clock::now();
    entries.emplace(key, CacheEntry{response, now, now + std::chrono::seconds(ttl), bytes, order.begin()});
    used += bytes;
}

void Cache::clear() {
    std::lock_guard<std::mutex> lock(mutex);
    entries.clear();
    order.clear();
    used = 0;
}
