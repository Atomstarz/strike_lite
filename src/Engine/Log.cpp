#include "Engine/Log.h"
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <string>

namespace Log {
namespace {
std::ofstream g_file;
std::mutex g_mutex;
std::chrono::steady_clock::time_point g_start = std::chrono::steady_clock::now();
}

void Init(const std::filesystem::path& dir, int keep) {
    std::lock_guard<std::mutex> lock(g_mutex);
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    // Ротация: удаляем самый старый, сдвигаем остальные
    std::filesystem::remove(dir / ("game.log." + std::to_string(keep - 1)), ec);
    for (int i = keep - 2; i >= 1; --i)
        std::filesystem::rename(dir / ("game.log." + std::to_string(i)), dir / ("game.log." + std::to_string(i + 1)), ec);
    std::filesystem::rename(dir / "game.log", dir / "game.log.1", ec);
    g_file.open(dir / "game.log", std::ios::trunc);
    g_start = std::chrono::steady_clock::now();
}

void Write(const char* level, const char* fmt, ...) {
    char msg[2048];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(msg, sizeof msg, fmt, args);
    va_end(args);
    double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
    char line[2200];
    std::snprintf(line, sizeof line, "[%9.3f] %-5s %s\n", t, level, msg);
    std::lock_guard<std::mutex> lock(g_mutex);
    std::fputs(line, stderr);
    if (g_file.is_open()) { g_file << line; g_file.flush(); }      // flush: при падении лог не теряется
}

void Shutdown() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_file.is_open()) g_file.close();
}
}
