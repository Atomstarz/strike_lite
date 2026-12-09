#pragma once
// Простой файловый лог без зависимостей от ОС и raylib. Ротация: game.log -> game.log.1 -> game.log.2.
// Время в логе — секунды с запуска (steady_clock): не зависит от часовых поясов и платформенных localtime.
#include <filesystem>

namespace Log {
void Init(const std::filesystem::path& dir, int keep = 3);
void Write(const char* level, const char* fmt, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
void Shutdown();
}
