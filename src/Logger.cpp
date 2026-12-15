#include "Logger.h"
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>

Logger::Logger() : file("access.log", std::ios::app) {
    if (!file) throw std::runtime_error("Cannot write access.log");
}

void Logger::write(const std::string& ip, const std::string& url, int status, const std::string& cache) {
    std::lock_guard<std::mutex> lock(mutex);
    ++requests;
    if (cache == "HIT") ++hits;
    if (cache == "BLOCK") ++blocked;
    auto now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    file << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << ' ' << ip << ' '
         << url.substr(0, url.find('?')) << ' ' << status << ' ' << cache << std::endl;
}

std::string Logger::stats() {
    std::lock_guard<std::mutex> lock(mutex);
    std::ostringstream result;
    result << "Requests: " << requests << " | HIT: " << hits << " (" << std::fixed
           << std::setprecision(1) << (requests ? 100.0 * hits / requests : 0.0)
           << "%) | Blocked: " << blocked;
    return result.str();
}
