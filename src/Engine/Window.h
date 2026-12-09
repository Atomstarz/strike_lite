#pragma once
// Обёртка над окном raylib: разрешение, Windowed / Borderless / Fullscreen, VSync, лимит FPS.
#include <string>

class Window {
public:
    Window(const std::string& title, int w, int h, int displayMode, bool msaa = true, bool vsync = false);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    bool shouldClose() const;
    void applyDisplay(int w, int h, int displayMode);  // 0 Windowed, 1 Borderless, 2 Fullscreen
    void toggleFullscreen();                           // Alt+Enter (Windowed <-> Borderless)
    bool isFullscreen() const { return mode_ != 0; }
    int displayMode() const { return mode_; }
    int windowWidth() const { return winW_; }
    int windowHeight() const { return winH_; }
    void setVsync(bool on);
    void setMaxFps(int fps);                           // 0 = без ограничения

private:
    int winW_, winH_;
    int mode_ = 0;
};