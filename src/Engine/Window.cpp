#include "Engine/Window.h"
#include <algorithm>
#include "raylib.h"

static void applyIcon() {
    Image img = {};
    if (FileExists("icon.png")) img = LoadImage("icon.png");
    if (!img.data) {
        img = GenImageColor(64, 64, Color{25, 28, 38, 255});
        Color o{240, 150, 30, 255};
        ImageDrawCircle(&img, 32, 32, 20, o);
        ImageDrawCircle(&img, 32, 32, 15, Color{25, 28, 38, 255});
        ImageDrawRectangle(&img, 30, 6, 4, 52, o);
        ImageDrawRectangle(&img, 6, 30, 52, 4, o);
    }
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    SetWindowIcon(img);
    UnloadImage(img);
}

Window::Window(const std::string& title, int w, int h, int displayMode, bool msaa, bool vsync)
    : winW_(std::clamp(w, 800, 3840)), winH_(std::clamp(h, 600, 2160)), mode_(0) {
    unsigned int flags = FLAG_WINDOW_RESIZABLE;
    if (msaa) flags |= FLAG_MSAA_4X_HINT;
    if (vsync) flags |= FLAG_VSYNC_HINT;
    SetConfigFlags(flags);
    InitWindow(std::min(winW_, 1280), std::min(winH_, 720), title.c_str());
    SetExitKey(KEY_NULL);
    applyIcon();
    applyDisplay(winW_, winH_, displayMode);
    setVsync(vsync);
}

Window::~Window() { CloseWindow(); }

bool Window::shouldClose() const { return WindowShouldClose(); }

void Window::applyDisplay(int w, int h, int displayMode) {
    displayMode = std::clamp(displayMode, 0, 2);
    int m = GetCurrentMonitor();
    int mw = std::max(800, GetMonitorWidth(m));
    int mh = std::max(600, GetMonitorHeight(m));
    Vector2 mp = GetMonitorPosition(m);

    if (IsWindowFullscreen()) ToggleFullscreen();
    if (IsWindowState(FLAG_WINDOW_UNDECORATED)) ClearWindowState(FLAG_WINDOW_UNDECORATED);
    if (IsWindowState(FLAG_WINDOW_MAXIMIZED)) RestoreWindow();

    winW_ = std::clamp(w, 800, mw);
    winH_ = std::clamp(h, 600, mh);
    mode_ = displayMode;

    if (displayMode == 0) {
        SetWindowSize(winW_, winH_);
        int px = (int)mp.x + std::max(0, (mw - winW_) / 2);
        int py = (int)mp.y + std::max(winH_ < mh - 36 ? 32 : 0, (mh - winH_) / 2);
        SetWindowPosition(px, py);
    } else if (displayMode == 1) {
        SetWindowState(FLAG_WINDOW_UNDECORATED);
        SetWindowSize(mw, mh);
        SetWindowPosition((int)mp.x, (int)mp.y);
    } else {
        SetWindowSize(winW_, winH_);
        ToggleFullscreen();
    }
}

void Window::toggleFullscreen() {
    applyDisplay(winW_, winH_, mode_ == 0 ? 1 : 0);
}

void Window::setVsync(bool on) {
    if (on) SetWindowState(FLAG_VSYNC_HINT);
    else ClearWindowState(FLAG_VSYNC_HINT);
}

void Window::setMaxFps(int fps) { SetTargetFPS(fps); }