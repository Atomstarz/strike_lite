#include "Platform/Platform.h"
#include <cstring>

namespace platform {
namespace {
std::unique_ptr<IPlatform> g_platform;
bool g_portable = false;
std::filesystem::path g_config, g_logs;
}

void Init(int argc, char** argv) {
    g_platform = CreatePlatform();
    std::filesystem::path exe = g_platform->ExeDir();
    std::error_code ec;
    for (int i = 1; i < argc; ++i) if (std::strcmp(argv[i], "--portable") == 0) g_portable = true;
    if (std::filesystem::exists(exe / "portable.txt", ec)) g_portable = true;

    if (g_portable) { g_config = exe / "data" / "config"; g_logs = exe / "data" / "logs"; }
    else { g_config = g_platform->UserConfigDir(); g_logs = g_platform->UserDataDir() / "logs"; }
    std::filesystem::create_directories(g_config, ec);
    std::filesystem::create_directories(g_logs, ec);
    std::filesystem::current_path(exe, ec);
    g_platform->InstallCrashHandler(g_logs);
}

IPlatform& Get() { return *g_platform; }
bool Portable() { return g_portable; }
std::filesystem::path ConfigDir() { return g_config; }
std::filesystem::path LogDir() { return g_logs; }

std::string ConfigFile(const std::string& name) {
    std::error_code ec;
    std::filesystem::path target = g_config / FromUtf8(name);
    std::filesystem::path legacy = g_platform->ExeDir() / FromUtf8(name);
    if (!std::filesystem::exists(target, ec) && std::filesystem::exists(legacy, ec))
        std::filesystem::copy_file(legacy, target, ec);          // миграция старых настроек
    return target.u8string();
}

} // namespace platform
