#include "UrlFilter.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

static bool matchMask(const std::string& pattern, const std::string& text) {
    size_t i = 0, j = 0, star = std::string::npos, retry = 0;
    while (j < text.size()) {
        if (i < pattern.size() && pattern[i] == '*') {
            star = i++;
            retry = j;
        } else if (i < pattern.size() && pattern[i] == text[j]) {
            ++i;
            ++j;
        } else if (star != std::string::npos) {
            i = star + 1;
            j = ++retry;
        } else {
            return false;
        }
    }
    while (i < pattern.size() && pattern[i] == '*') ++i;
    return i == pattern.size();
}

bool FilterRule::matches(const HttpRequest& request) const {
    if (pattern.find('/') != std::string::npos)
        return matchMask(pattern, lower(request.url));
    if (pattern.find('*') != std::string::npos)
        return matchMask(pattern, request.host);
    const auto& host = request.host;
    if (host == pattern) return true;
    if (host.size() <= pattern.size()) return false;
    auto start = host.size() - pattern.size();
    return host[start - 1] == '.' && host.compare(start, pattern.size(), pattern) == 0;
}

UrlFilter::UrlFilter(const std::string& file) : file(file) {
    reload();
}

void UrlFilter::reload() {
    std::ifstream input(file);
    if (!input) throw std::runtime_error("Cannot open " + file);
    std::vector<FilterRule> next;
    std::string line;
    int lineNumber = 0;
    while (std::getline(input, line)) {
        ++lineNumber;
        if (lineNumber == 1 && line.rfind("\xef\xbb\xbf", 0) == 0) line.erase(0, 3);
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::istringstream fields(line);
        std::string action, pattern, extra;
        if (!(fields >> action >> pattern) || fields >> extra ||
            (action != "ALLOW" && action != "DENY"))
            throw std::runtime_error(file + ": invalid rule at line " + std::to_string(lineNumber));
        next.push_back({action == "ALLOW", lower(pattern)});
    }
    if (input.bad()) throw std::runtime_error("Cannot read " + file);
    std::lock_guard<std::mutex> lock(mutex);
    rules.swap(next);
}

bool UrlFilter::isAllowed(const HttpRequest& request) const {
    std::lock_guard<std::mutex> lock(mutex);
    for (const auto& rule : rules)
        if (rule.matches(request)) return rule.allow;
    return true;
}
