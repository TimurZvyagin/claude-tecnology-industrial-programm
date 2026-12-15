#pragma once
#include <fstream>
#include <mutex>

class Logger {
public:
    Logger();
    void write(const std::string& ip, const std::string& url, int status, const std::string& cache);
    std::string stats();
private:
    std::ofstream file;
    std::mutex mutex;
    size_t requests = 0, hits = 0, blocked = 0;
};
