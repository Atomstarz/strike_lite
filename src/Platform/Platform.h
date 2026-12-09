#pragma once
// Платформенный слой: всё, что зависит от ОС, спрятано за IPlatform. Игровой код не содержит #ifdef.
// Реализации: platform_linux.cpp (Linux/POSIX) и platform_win.cpp (Windows) — CMake выбирает нужную.
// Пути везде std::filesystem::path и UTF-8 (std::string) — никакого wchar_t в игровом коде.
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>

namespace platform {

class IPlatform {
public:
    virtual ~IPlatform() = default;
    virtual std::filesystem::path ExeDir() const = 0;          // каталог исполняемого файла (там лежат assets/)
    virtual std::filesystem::path UserConfigDir() const = 0;   // ~/.config/StrikeLite | %APPDATA%\StrikeLite
    virtual std::filesystem::path UserDataDir() const = 0;     // ~/.local/share/StrikeLite | %LOCALAPPDATA%\StrikeLite
    virtual const char* OsName() const = 0;
    virtual size_t ResidentMemoryKB() const = 0;               // для метрик производительности
    // Краш-хендлер: Linux — backtrace в crash.txt; Windows — minidump (.dmp) + crash.txt в dumpDir.
    virtual void InstallCrashHandler(const std::filesystem::path& dumpDir) = 0;
    virtual void ShowFatalError(const std::string& title, const std::string& message) = 0;
    // Ярлыки в меню приложений и на рабочем столе. Linux: создаёт при первом запуске (AppImage, tar.gz) и обновляет,
    // если файл игры переехал; force — пересоздать. Windows: ярлыки ставит установщик, здесь ничего не делается.
    virtual void EnsureShortcuts(bool force) = 0;
    virtual void RemoveShortcuts() = 0;
};

// Фабрика (определена в platform_linux.cpp / platform_win.cpp)
std::unique_ptr<IPlatform> CreatePlatform();

// ---- Общая часть (platform_common.cpp, без #ifdef) ----
// Init: создаёт платформу, определяет портативный режим, создаёт каталоги, переходит в каталог exe
// (относительные пути assets/... работают при любом способе запуска), ставит краш-хендлер.
void Init(int argc, char** argv);
IPlatform& Get();
bool Portable();                           // файл portable.txt рядом с exe или ключ --portable
std::filesystem::path ConfigDir();
std::filesystem::path LogDir();
// UTF-8 путь к файлу настроек. Если файла нет, а старый лежит рядом с exe (версии до 0.9) — переносит его.
std::string ConfigFile(const std::string& name);
inline std::filesystem::path FromUtf8(const std::string& s) { return std::filesystem::u8path(s); }

} // namespace platform
