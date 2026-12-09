// Windows: пути через SHGetFolderPathW (в UTF-8 наружу), minidump через dbghelp.
// Манифест приложения включает UTF-8 как ANSI-кодовую страницу (Win10 1903+), поэтому и fopen из сторонних
// библиотек корректно работает с кириллицей в путях.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "Platform/Platform.h"
#include <windows.h>
#include <shlobj.h>
#include <dbghelp.h>
#include <psapi.h>
#include <cstdio>
#include <cwchar>
#include <string>

// Ноутбуки с двумя видеокартами: без этих экспортов Windows часто запускает игру на встроенной графике.
// Драйверы NVIDIA Optimus и AMD PowerXpress ищут эти переменные в exe и переключаются на дискретную GPU.
extern "C" {
    __declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

namespace platform {
    namespace {

        wchar_t g_dumpDir[MAX_PATH * 2] = L"";

        std::wstring ToWide(const std::string& s) {
            if (s.empty()) return {};
            int n = ::MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
            std::wstring w((size_t)n, L'\0');
            ::MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &w[0], n);
            return w;
        }

        std::filesystem::path KnownFolder(int csidl) {
            wchar_t buf[MAX_PATH] = L"";
            if (SUCCEEDED(::SHGetFolderPathW(nullptr, csidl, nullptr, SHGFP_TYPE_CURRENT, buf))) return std::filesystem::path(buf);
            return std::filesystem::temp_directory_path();
        }

        // Необработанное исключение: пишем minidump и краткий crash.txt (код и адрес исключения).
        LONG WINAPI CrashFilter(EXCEPTION_POINTERS* ep) {
            std::wstring base = g_dumpDir;
            HANDLE f = ::CreateFileW((base + L"\\crash.dmp").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (f != INVALID_HANDLE_VALUE) {
                MINIDUMP_EXCEPTION_INFORMATION mei;
                mei.ThreadId = ::GetCurrentThreadId();
                mei.ExceptionPointers = ep;
                mei.ClientPointers = FALSE;
                ::MiniDumpWriteDump(::GetCurrentProcess(), ::GetCurrentProcessId(), f, MiniDumpNormal, &mei, nullptr, nullptr);
                ::CloseHandle(f);
            }
            HANDLE t = ::CreateFileW((base + L"\\crash.txt").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (t != INVALID_HANDLE_VALUE) {
                char text[160];
                int n = std::snprintf(text, sizeof text, "Strike Lite crashed: code 0x%08lX at %p\r\n",
                                      (unsigned long)ep->ExceptionRecord->ExceptionCode, ep->ExceptionRecord->ExceptionAddress);
                DWORD w = 0;
                if (n > 0) ::WriteFile(t, text, (DWORD)n, &w, nullptr);
                ::CloseHandle(t);
            }
            return EXCEPTION_EXECUTE_HANDLER;
        }

        class WindowsPlatform : public IPlatform {
        public:
            std::filesystem::path ExeDir() const override {
                std::wstring buf(32768, L'\0');
                DWORD n = ::GetModuleFileNameW(nullptr, &buf[0], (DWORD)buf.size());
                buf.resize(n);
                return std::filesystem::path(buf).parent_path();
            }
            std::filesystem::path UserConfigDir() const override { return KnownFolder(CSIDL_APPDATA) / L"StrikeLite"; }
            std::filesystem::path UserDataDir() const override { return KnownFolder(CSIDL_LOCAL_APPDATA) / L"StrikeLite"; }
            const char* OsName() const override { return "Windows"; }

            size_t ResidentMemoryKB() const override {
                PROCESS_MEMORY_COUNTERS pmc;
                if (::GetProcessMemoryInfo(::GetCurrentProcess(), &pmc, sizeof pmc)) return (size_t)(pmc.WorkingSetSize / 1024);
                return 0;
            }

            void InstallCrashHandler(const std::filesystem::path& dumpDir) override {
                std::wstring w = dumpDir.wstring();
                wcsncpy(g_dumpDir, w.c_str(), (sizeof g_dumpDir / sizeof g_dumpDir[0]) - 1);
                ::SetUnhandledExceptionFilter(CrashFilter);
            }

            void ShowFatalError(const std::string& title, const std::string& message) override {
                ::MessageBoxW(nullptr, ToWide(message).c_str(), ToWide(title).c_str(), MB_OK | MB_ICONERROR);
            }
            // Ярлыки на рабочем столе и в меню «Пуск» создаёт установщик (installer.nsi) или Create-Shortcuts.bat для портативной версии
            void EnsureShortcuts(bool) override {}
            void RemoveShortcuts() override {}
        };

    } // namespace

    std::unique_ptr<IPlatform> CreatePlatform() { return std::make_unique<WindowsPlatform>(); }

} // namespace platform
