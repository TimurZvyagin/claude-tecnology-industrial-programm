#pragma once
#include "Http.h"
#include <mutex>

struct FilterRule {
    bool allow;
    std::string pattern;
    bool matches(const HttpRequest& request) const;
};

class UrlFilter {
public:
    explicit UrlFilter(const std::string& file);
    void reload();
    bool isAllowed(const HttpRequest& request) const;
private:
    std::string file;
    std::vector<FilterRule> rules;
    mutable std::mutex mutex;
};
