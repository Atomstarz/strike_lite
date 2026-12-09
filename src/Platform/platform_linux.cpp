// Linux/POSIX: пути по XDG, краш-хендлер через backtrace() (нужна glibc).
#include "Platform/Platform.h"
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <execinfo.h>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <unistd.h>

namespace platform {
namespace {

char g_crashPath[2048] = "";

// Обработчик сигнала: пишем номер сигнала и стек в crash.txt, затем завершаемся штатным способом.
void CrashSignal(int sig) {
    int fd = g_crashPath[0] ? ::open(g_crashPath, O_WRONLY | O_CREAT | O_TRUNC, 0644) : -1;
    if (fd >= 0) {
        char head[96];
        int n = std::snprintf(head, sizeof head, "Strike Lite crashed: signal %d\n", sig);
        if (n > 0) { ssize_t r = ::write(fd, head, (size_t)n); (void)r; }
        void* frames[64];
        int cnt = ::backtrace(frames, 64);
        ::backtrace_symbols_fd(frames, cnt, fd);
        ::close(fd);
    }
    std::signal(sig, SIG_DFL);
    std::raise(sig);
}

std::filesystem::path EnvDir(const char* var, const char* fallbackRel) {
    const char* v = std::getenv(var);
    if (v && *v) return v;
    const char* home = std::getenv("HOME");
    return std::filesystem::path(home ? home : "/tmp") / fallbackRel;
}

namespace fs = std::filesystem;

std::string ShQuote(const std::string& s) {                 // безопасная подстановка пути в команду shell
    std::string o = "'";
    for (char c : s) { if (c == '\'') o += "'\\''"; else o += c; }
    return o + "'";
}
std::string ExecQuote(const std::string& p) {               // поле Exec= в .desktop: в кавычках, спецсимволы экранируются
    std::string o = "\"";
    for (char c : p) {
        if (c == '"' || c == '`' || c == '$' || c == '\\') { o += '\\'; o += c; }
        else if (c == '%') o += "%%";
        else o += c;
    }
    return o + "\"";
}
std::string ReadFile(const fs::path& p) {
    std::ifstream f(p);
    std::stringstream ss; ss << f.rdbuf();
    return ss.str();
}
void WriteFile(const fs::path& p, const std::string& text) { std::ofstream f(p, std::ios::trunc); f << text; }
void Run(const std::string& cmd) { int rc = std::system((cmd + " >/dev/null 2>&1").c_str()); (void)rc; }   // вспомогательные утилиты, ошибки не критичны

fs::path DataHome() { return EnvDir("XDG_DATA_HOME", ".local/share"); }

// Папка рабочего стола: из ~/.config/user-dirs.dirs (может называться «Рабочий стол»), иначе ~/Desktop
fs::path DesktopDir() {
    const char* home = std::getenv("HOME");
    if (!home) return {};
    fs::path cfgHome = EnvDir("XDG_CONFIG_HOME", ".config");
    std::istringstream in(ReadFile(cfgHome / "user-dirs.dirs"));
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("XDG_DESKTOP_DIR=", 0) != 0) continue;
        std::string v = line.substr(16);
        if (v.size() >= 2 && v.front() == '"') v = v.substr(1, v.size() - 2);
        size_t h = v.find("$HOME");
        if (h != std::string::npos) v.replace(h, 5, home);
        return fs::path(v);
    }
    return fs::path(home) / "Desktop";
}

// Системный ярлык (например, из .deb) — тогда свой пункт меню не создаём, чтобы не было дубликатов
bool FindSystemEntry(fs::path& out) {
    const char* dirs = std::getenv("XDG_DATA_DIRS");
    std::string list = (dirs && *dirs) ? dirs : "/usr/local/share:/usr/share";
    std::stringstream ss(list);
    std::string d;
    std::error_code ec;
    while (std::getline(ss, d, ':')) {
        if (d.empty()) continue;
        fs::path f = fs::path(d) / "applications" / "strike-lite.desktop";
        if (fs::exists(f, ec)) { out = f; return true; }
    }
    return false;
}

std::string DesktopText(const std::string& target, const std::string& icon) {
    return "[Desktop Entry]\nType=Application\nVersion=1.0\nName=Strike Lite\nGenericName=Tactical shooter\n"
           "Comment=Tactical 5v5 shooter against bots\nExec=" + ExecQuote(target) + "\nIcon=" + icon +
           "\nTerminal=false\nCategories=Game;ActionGame;\nStartupWMClass=Strike Lite\n";
}

void MakeExecutable(const fs::path& f) {
    std::error_code ec;
    fs::permissions(f, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec,
                    fs::perm_options::replace, ec);
}

class LinuxPlatform : public IPlatform {
public:
    std::filesystem::path ExeDir() const override {
        char buf[4096];
        ssize_t n = ::readlink("/proc/self/exe", buf, sizeof buf - 1);
        if (n <= 0) return std::filesystem::current_path();
        buf[n] = 0;
        return std::filesystem::path(buf).parent_path();
    }
    std::filesystem::path UserConfigDir() const override { return EnvDir("XDG_CONFIG_HOME", ".config") / "StrikeLite"; }
    std::filesystem::path UserDataDir() const override { return EnvDir("XDG_DATA_HOME", ".local/share") / "StrikeLite"; }
    const char* OsName() const override { return "Linux"; }

    size_t ResidentMemoryKB() const override {
        FILE* f = std::fopen("/proc/self/status", "r");
        if (!f) return 0;
        char line[256]; size_t kb = 0;
        while (std::fgets(line, sizeof line, f)) if (std::sscanf(line, "VmRSS: %zu kB", &kb) == 1) break;
        std::fclose(f);
        return kb;
    }

    void InstallCrashHandler(const std::filesystem::path& dumpDir) override {
        std::string p = (dumpDir / "crash.txt").string();
        std::snprintf(g_crashPath, sizeof g_crashPath, "%s", p.c_str());
        void* warm[1]; ::backtrace(warm, 1);                    // прогрев: первый вызов backtrace может аллоцировать
        for (int s : {SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS}) std::signal(s, CrashSignal);
    }

    void ShowFatalError(const std::string& title, const std::string& message) override {
        std::fprintf(stderr, "%s: %s\n", title.c_str(), message.c_str());
    }

    // Что запускать из ярлыка: файл AppImage (переменная APPIMAGE), иначе сам исполняемый файл
    std::string LaunchTarget() const {
        std::error_code ec;
        const char* ai = std::getenv("APPIMAGE");
        if (ai && *ai && fs::exists(ai, ec)) return ai;
        char buf[4096];
        ssize_t n = ::readlink("/proc/self/exe", buf, sizeof buf - 1);
        if (n <= 0) return {};
        buf[n] = 0;
        return buf;
    }

    void EnsureShortcuts(bool force) override {
        std::error_code ec;
        const fs::path marker = UserConfigDir() / "shortcuts.done";
        const std::string target = LaunchTarget();
        if (target.empty()) return;
        if (!force && ReadFile(marker) == target) return;                   // уже создано для этого файла игры

        // Иконка в пользовательскую тему (переживает перемещение папки с игрой)
        fs::path iconDst = DataHome() / "icons/hicolor/256x256/apps/strike-lite.png";
        fs::create_directories(iconDst.parent_path(), ec);
        fs::path iconSrc = ExeDir() / "icon.png";
        if (fs::exists(iconSrc, ec)) fs::copy_file(iconSrc, iconDst, fs::copy_options::overwrite_existing, ec);

        const std::string text = DesktopText(target, iconDst.string());
        fs::path sysEntry;
        const bool haveSystem = FindSystemEntry(sysEntry);
        if (!haveSystem) {                                                   // пункт в меню приложений
            fs::path apps = DataHome() / "applications";
            fs::create_directories(apps, ec);
            WriteFile(apps / "strike-lite.desktop", text);
            MakeExecutable(apps / "strike-lite.desktop");
            Run("update-desktop-database " + ShQuote(apps.string()));
        }
        fs::path desk = DesktopDir();                                        // ярлык на рабочем столе
        if (!desk.empty() && fs::is_directory(desk, ec)) {
            fs::path f = desk / "strike-lite.desktop";
            WriteFile(f, haveSystem ? ReadFile(sysEntry) : text);
            MakeExecutable(f);
            Run("gio set " + ShQuote(f.string()) + " metadata::trusted true");   // GNOME: пометить доверенным
        }
        fs::create_directories(marker.parent_path(), ec);
        WriteFile(marker, target);
    }

    void RemoveShortcuts() override {
        std::error_code ec;
        fs::remove(DataHome() / "applications" / "strike-lite.desktop", ec);
        fs::remove(DataHome() / "icons/hicolor/256x256/apps/strike-lite.png", ec);
        fs::path desk = DesktopDir();
        if (!desk.empty()) fs::remove(desk / "strike-lite.desktop", ec);
        fs::remove(UserConfigDir() / "shortcuts.done", ec);
        Run("update-desktop-database " + ShQuote((DataHome() / "applications").string()));
    }
};

} // namespace

std::unique_ptr<IPlatform> CreatePlatform() { return std::make_unique<LinuxPlatform>(); }

} // namespace platform
