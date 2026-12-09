#pragma once
// Меню настроек в стиле CS2: верхние вкладки, ползунки с перетаскиванием и вводом чисел,
// разрешения экрана (4:3 и 16:9), Windowed/Borderless/Fullscreen, VSync, пресеты и превью прицела.
#include <string>
#include "Engine/Audio.h"
#include "Engine/Input.h"
#include "Engine/Settings.h"
#include "Engine/Window.h"
#include "UI/HUD.h"

class OptionsUI {
public:
    void open(const Settings& s);
    void syncDisplay(const Settings& s);
    bool update(Settings& s, Window& win, Audio& audio, Input& input);
    void draw(const Settings& s, const HUD& hud, const HudData& previewHud) const;

private:
    int tab_ = 0;                // 0 Video, 1 Audio, 2 Mouse, 3 Keys, 4 Crosshair, 5 Gameplay
    int dragId_ = -1;
    int editId_ = -1;
    std::string editBuf_;
    int rebindIdx_ = -1;
    int pendingW_ = 1280, pendingH_ = 720;
    int pendingMode_ = 0;        // 0 Windowed, 1 Borderless, 2 Fullscreen
};