#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>
#include "raylib.h"
#include "version.h"
#include "Engine/Log.h"
#include "Game/Game.h"
#include "Platform/Platform.h"

// Сообщения raylib (инициализация GL, аудио, загрузка файлов) пишем в общий лог
static void RaylibLog(int level, const char* text, va_list args) {
    static const char* names[] = {"ALL", "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL", "NONE"};
    char buf[1024];
    std::vsnprintf(buf, sizeof buf, text, args);
    Log::Write(names[level < 0 || level > 7 ? 7 : level], "[raylib] %s", buf);
}

int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i)
        if (std::strcmp(argv[i], "--version") == 0) { std::printf("Strike Lite %s (%s)\n", STRIKE_VERSION, STRIKE_GIT_HASH); return 0; }

    platform::Init(argc, argv);                           // каталоги, портативный режим, краш-хендлер
    bool noShortcuts = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--no-shortcuts") == 0) noShortcuts = true;
        if (std::strcmp(argv[i], "--install-shortcuts") == 0) {            // создать ярлыки и выйти (используют install.sh и .deb)
            platform::Get().EnsureShortcuts(true);
            std::printf("Shortcuts created (menu + desktop).\n");
            return 0;
        }
        if (std::strcmp(argv[i], "--remove-shortcuts") == 0) {
            platform::Get().RemoveShortcuts();
            std::printf("Shortcuts removed.\n");
            return 0;
        }
    }
    Log::Init(platform::LogDir());
    Log::Write("INFO", "Strike Lite %s (%s, %s) on %s%s", STRIKE_VERSION, STRIKE_GIT_HASH, STRIKE_BUILD_TYPE,
               platform::Get().OsName(), platform::Portable() ? " [portable]" : "");
    Log::Write("INFO", "config: %s", platform::ConfigDir().u8string().c_str());
    SetTraceLogCallback(RaylibLog);
    // Первый запуск: ярлык в меню приложений и на рабочем столе (Linux). Не для портативного режима; отключается STRIKE_NO_SHORTCUTS=1 или --no-shortcuts
    if (!noShortcuts && !platform::Portable() && !std::getenv("STRIKE_NO_SHORTCUTS")) platform::Get().EnsureShortcuts(false);

    int rc = 0;
    try {
        Game game;
        game.run();
    } catch (const std::exception& e) {
        Log::Write("FATAL", "Unhandled exception: %s", e.what());
        platform::Get().ShowFatalError("Strike Lite", std::string("Critical error: ") + e.what() +
                                       "\n\nLog: " + platform::LogDir().u8string());
        rc = 1;
    }
    Log::Write("INFO", "Clean exit");
    Log::Shutdown();
    return rc;
}
