#include "UI/OptionsUI.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "raylib.h"
#include "UI/Theme.h"

namespace {
struct ResPreset { int w, h; const char* label; };
constexpr ResPreset kRes[] = {
    {1024, 768,  "1024x768 4:3"},
    {1280, 960,  "1280x960 4:3"},
    {1440, 1080, "1440x1080 4:3"},
    {1280, 720,  "1280x720 16:9"},
    {1366, 768,  "1366x768 16:9"},
    {1600, 900,  "1600x900 16:9"},
    {1920, 1080, "1920x1080 16:9"},
    {2560, 1440, "2560x1440 16:9"},
};
constexpr int kResCount = (int)(sizeof(kRes) / sizeof(kRes[0]));
const char* kTabs[6] = {"VIDEO", "AUDIO", "MOUSE", "KEYS", "CROSSHAIR", "GAMEPLAY"};
const Color kCrossPal[6] = {{0, 255, 120, 255}, {255, 60, 60, 255}, {0, 220, 255, 255}, {255, 230, 60, 255}, {255, 255, 255, 255}, {255, 80, 255, 255}};
const Color kEnemyPal[4] = {{255, 50, 40, 255}, {255, 140, 20, 255}, {235, 60, 235, 255}, {255, 235, 40, 255}};

struct Layout {
    float W, H, s;
    Rectangle panel, tabBar, content, backBtn, applyBtn;
    float rowH, gapY;
    float vGridY, vBtnH, vGap, vRowsY, vRowH, vRowGap;
    int fs, fsSm, fsTitle;
};

Layout makeLayout() {
    Layout L{};
    L.W = (float)GetScreenWidth();
    L.H = (float)GetScreenHeight();
    L.s = std::clamp(std::min(L.W / 1280.f, L.H / 720.f), 0.72f, 1.55f);

    float pw = std::clamp(L.W * 0.88f, std::min(720.f, L.W - 24.f), 1180.f);
    float ph = std::clamp(L.H * 0.88f, std::min(520.f, L.H - 20.f), 840.f);
    L.panel = {(L.W - pw) * 0.5f, (L.H - ph) * 0.5f, pw, ph};

    float pad = 20.f * L.s;
    float hdrH = 44.f * L.s;
    float tabH = 34.f * L.s;
    float footH = 40.f * L.s;
    L.tabBar = {L.panel.x + pad, L.panel.y + hdrH, pw - 2.f * pad, tabH};

    float cTop = L.tabBar.y + L.tabBar.height + 12.f * L.s;
    float cBot = L.panel.y + ph - footH - 18.f * L.s;
    L.content = {L.panel.x + pad, cTop, pw - 2.f * pad, std::max(240.f, cBot - cTop)};

    L.backBtn  = {L.panel.x + pad, L.panel.y + ph - footH - 10.f * L.s, 175.f * L.s, footH};
    L.applyBtn = {L.panel.x + pw - pad - 235.f * L.s, L.backBtn.y, 235.f * L.s, footH};

    // Общие строки (8 строк гарантированно влезают в content.height без переполнения)
    L.gapY = 6.f * L.s;
    L.rowH = std::min(38.f * L.s, (L.content.height - 7.f * L.gapY) / 8.f);

    // Вкладка VIDEO: заголовок + сетка разрешений 2x4 + 8 строк (строго по высоте content!)
    float vLabelH = 20.f * L.s;
    L.vGap = 5.f * L.s;
    L.vBtnH = std::clamp(L.content.height * 0.068f, 24.f, 34.f);
    L.vGridY = L.content.y + vLabelH;
    L.vRowsY = L.vGridY + 2.f * L.vBtnH + L.vGap + 8.f * L.s;
    float vAvail = std::max(160.f, (L.content.y + L.content.height) - L.vRowsY);
    L.vRowGap = 5.f * L.s;
    L.vRowH = std::min(36.f * L.s, (vAvail - 7.f * L.vRowGap) / 8.f);

    L.fs = std::clamp((int)(L.vRowH * 0.52f), 13, 21);
    L.fsSm = std::clamp((int)(L.vRowH * 0.44f), 12, 17);
    L.fsTitle = std::clamp((int)(26.f * L.s), 18, 32);
    return L;
}

bool hit(Rectangle r, Vector2 m) { return CheckCollisionPointRec(m, r); }

Rectangle rowRect(const Layout& L, int idx, float widthFrac = 1.f) {
    return {L.content.x, L.content.y + idx * (L.rowH + L.gapY), L.content.width * widthFrac, L.rowH};
}
Rectangle vRowRect(const Layout& L, int idx) {
    return {L.content.x, L.vRowsY + idx * (L.vRowH + L.vRowGap), L.content.width, L.vRowH};
}

void drawBtn(Rectangle r, const char* text, int fs, bool active, bool accent = false) {
    bool hov = hit(r, GetMousePosition());
    Color fill = accent ? (hov ? Color{255, 180, 60, 255} : ui::kAccent)
                        : (active ? ui::kAccent : (hov ? Color{48, 56, 72, 235} : Color{30, 36, 48, 220}));
    Color tc = (active || accent) ? Color{20, 18, 16, 255} : ui::kText;
    ui::RoundRect(r, fill, 0.3f);
    ui::RoundLine(r, Color{255, 255, 255, (unsigned char)(active ? 115 : 34)}, 1.2f, 0.3f);
    int tw = ui::Measure(text, fs);
    ui::Draw(text, (int)(r.x + (r.width - tw) * 0.5f), (int)(r.y + (r.height - fs) * 0.5f), fs, tc);
}

void drawSliderRow(Rectangle r, const Layout& L, const char* label, float val, float lo, float hi,
                   const std::string& valText, bool editing) {
    ui::RoundRect(r, Color{22, 27, 38, 185}, 0.25f);
    ui::Draw(label, (int)(r.x + 12.f * L.s), (int)(r.y + (r.height - L.fs) * 0.5f), L.fs, ui::kText);
    float valW = 84.f * L.s;
    float trackX = r.x + r.width * 0.44f;
    float trackW = r.width * 0.56f - valW - 22.f * L.s;
    Rectangle track{trackX, r.y + r.height * 0.5f - 3.5f * L.s, trackW, 7.f * L.s};
    float t = std::clamp((val - lo) / std::max(1e-5f, hi - lo), 0.f, 1.f);
    ui::RoundRect(track, Color{45, 52, 68, 255}, 0.5f);
    if (t > 0.005f) ui::RoundRect({track.x, track.y, std::max(track.height, track.width * t), track.height}, ui::kAccent, 0.5f);
    float kx = track.x + track.width * t, ky = track.y + track.height * 0.5f;
    DrawCircle((int)kx, (int)ky, 7.5f * L.s, WHITE);
    DrawCircle((int)kx, (int)ky, 4.8f * L.s, ui::kAccent);

    Rectangle vBox{r.x + r.width - valW - 8.f * L.s, r.y + 3.f, valW, r.height - 6.f};
    ui::RoundRect(vBox, editing ? Color{48, 42, 24, 245} : Color{16, 20, 28, 235}, 0.25f);
    ui::RoundLine(vBox, editing ? ui::kAccent : Color{255, 255, 255, 45}, 1.5f, 0.25f);
    std::string shown = editing ? (valText + "_") : valText;
    int tw = ui::Measure(shown.c_str(), L.fsSm);
    ui::Draw(shown.c_str(), (int)(vBox.x + (vBox.width - tw) * 0.5f), (int)(vBox.y + (vBox.height - L.fsSm) * 0.5f), L.fsSm, editing ? ui::kAccent : ui::kText);
}

bool updateSliderFloat(Rectangle r, const Layout& L, int id, float& val, float lo, float hi, float step,
                       int& dragId, int& editId, std::string& editBuf, bool allowFloat) {
    Vector2 m = GetMousePosition();
    float valW = 84.f * L.s;
    float trackX = r.x + r.width * 0.44f;
    float trackW = r.width * 0.56f - valW - 22.f * L.s;
    Rectangle trackHit{trackX - 8.f * L.s, r.y + 2.f, trackW + 16.f * L.s, r.height - 4.f};
    Rectangle vBox{r.x + r.width - valW - 8.f * L.s, r.y + 3.f, valW, r.height - 6.f};

    bool changed = false;
    if (editId == id && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !hit(vBox, m)) {
        try { val = std::clamp(std::stof(editBuf), lo, hi); changed = true; } catch (...) {}
        editId = -1;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (hit(vBox, m)) {
            editId = id;
            dragId = -1;
            char b[32];
            if (allowFloat) std::snprintf(b, sizeof b, "%.2f", val);
            else std::snprintf(b, sizeof b, "%d", (int)std::lround(val));
            editBuf = b;
            while (GetCharPressed() > 0) {}
            return changed;
        }
        if (hit(trackHit, m)) { dragId = id; editId = -1; }
    }
    if (dragId == id) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            float t = std::clamp((m.x - trackX) / std::max(1.f, trackW), 0.f, 1.f);
            float nv = std::clamp(std::round((lo + t * (hi - lo)) / step) * step, lo, hi);
            if (std::fabs(nv - val) > 1e-4f) { val = nv; changed = true; }
        } else {
            dragId = -1;
        }
    }
    if (editId == id) {
        int ch = 0;
        while ((ch = GetCharPressed()) > 0) {
            bool ok = (ch >= '0' && ch <= '9') || (allowFloat && ch == '.') || (lo < 0.f && ch == '-' && editBuf.empty());
            if (ok && editBuf.size() < 8) editBuf.push_back((char)ch);
        }
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !editBuf.empty()) editBuf.pop_back();
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
            try { val = std::clamp(std::stof(editBuf), lo, hi); changed = true; } catch (...) {}
            editId = -1;
        } else if (IsKeyPressed(KEY_ESCAPE)) {
            editId = -1;
        }
        return changed;
    }
    if (hit(r, m)) {
        float w = GetMouseWheelMove();
        if (w != 0.f) {
            val = std::clamp(std::round((val + (w > 0 ? step : -step)) / step) * step, lo, hi);
            changed = true;
        }
    }
    return changed;
}

void drawToggleRow(Rectangle r, const Layout& L, const char* label, bool on, const char* onTxt = "ON", const char* offTxt = "OFF") {
    ui::RoundRect(r, Color{22, 27, 38, 185}, 0.25f);
    ui::Draw(label, (int)(r.x + 12.f * L.s), (int)(r.y + (r.height - L.fs) * 0.5f), L.fs, ui::kText);
    float bw = 104.f * L.s;
    Rectangle b{r.x + r.width - bw - 8.f * L.s, r.y + 3.f, bw, r.height - 6.f};
    ui::RoundRect(b, on ? Color{46, 170, 96, 240} : Color{42, 48, 62, 230}, 0.35f);
    const char* txt = on ? onTxt : offTxt;
    int tw = ui::Measure(txt, L.fsSm);
    ui::Draw(txt, (int)(b.x + (b.width - tw) * 0.5f), (int)(b.y + (b.height - L.fsSm) * 0.5f), L.fsSm, WHITE);
}

bool updateToggleRow(Rectangle r, const Layout& L, bool& v) {
    (void)L;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hit(r, GetMousePosition())) {
        v = !v;
        return true;
    }
    return false;
}

void drawSegmentedRow(Rectangle r, const Layout& L, const char* label, const char* const* opts, int count, int current) {
    ui::RoundRect(r, Color{22, 27, 38, 185}, 0.25f);
    ui::Draw(label, (int)(r.x + 12.f * L.s), (int)(r.y + (r.height - L.fs) * 0.5f), L.fs, ui::kText);
    float areaX = r.x + r.width * 0.44f;
    float areaW = r.width * 0.56f - 8.f * L.s;
    float gap = 5.f * L.s;
    float bw = (areaW - gap * (count - 1)) / (float)count;
    for (int i = 0; i < count; ++i) {
        Rectangle b{areaX + i * (bw + gap), r.y + 3.f, bw, r.height - 6.f};
        drawBtn(b, opts[i], L.fsSm, i == current);
    }
}

bool updateSegmentedRow(Rectangle r, const Layout& L, int count, int& current) {
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return false;
    Vector2 m = GetMousePosition();
    float areaX = r.x + r.width * 0.44f;
    float areaW = r.width * 0.56f - 8.f * L.s;
    float gap = 5.f * L.s;
    float bw = (areaW - gap * (count - 1)) / (float)count;
    for (int i = 0; i < count; ++i) {
        Rectangle b{areaX + i * (bw + gap), r.y + 3.f, bw, r.height - 6.f};
        if (hit(b, m)) { current = i; return true; }
    }
    return false;
}

void drawColorRow(Rectangle r, const Layout& L, const char* label, const Color* pal, int count, int current) {
    ui::RoundRect(r, Color{22, 27, 38, 185}, 0.25f);
    ui::Draw(label, (int)(r.x + 12.f * L.s), (int)(r.y + (r.height - L.fs) * 0.5f), L.fs, ui::kText);
    float areaX = r.x + r.width * 0.44f;
    float sz = std::max(14.f, r.height - 8.f);
    float gap = 8.f * L.s;
    for (int i = 0; i < count; ++i) {
        Rectangle b{areaX + i * (sz + gap), r.y + (r.height - sz) * 0.5f, sz, sz};
        ui::RoundRect(b, pal[i], 0.3f);
        if (i == current) ui::RoundLine({b.x - 2, b.y - 2, b.width + 4, b.height + 4}, WHITE, 2.5f, 0.3f);
    }
}

bool updateColorRow(Rectangle r, const Layout& L, int count, int& current) {
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return false;
    Vector2 m = GetMousePosition();
    float areaX = r.x + r.width * 0.44f;
    float sz = std::max(14.f, r.height - 8.f);
    float gap = 8.f * L.s;
    for (int i = 0; i < count; ++i) {
        Rectangle b{areaX + i * (sz + gap), r.y + (r.height - sz) * 0.5f, sz, sz};
        if (hit(b, m)) { current = i; return true; }
    }
    return false;
}
} // namespace

void OptionsUI::open(const Settings& s) {
    dragId_ = -1;
    editId_ = -1;
    rebindIdx_ = -1;
    syncDisplay(s);
}

void OptionsUI::syncDisplay(const Settings& s) {
    pendingW_ = s.resW;
    pendingH_ = s.resH;
    pendingMode_ = s.displayMode;
}

bool OptionsUI::update(Settings& s, Window& win, Audio& audio, Input& input) {
    Layout L = makeLayout();
    Vector2 m = GetMousePosition();

    if (rebindIdx_ >= 0 && rebindIdx_ < kActionCount) {
        int k = GetKeyPressed();
        if (k == 0) {
            float w = GetMouseWheelMove();
            if (w > 0.f) k = kWheelUp;
            else if (w < 0.f) k = kWheelDown;
            else for (int b = MOUSE_BUTTON_MIDDLE; b <= MOUSE_BUTTON_EXTRA; ++b)
                if (IsMouseButtonPressed(b)) k = kMouseBtnBase + b;
        }
        if (k == KEY_ESCAPE) rebindIdx_ = -1;
        else if (k > 0) {
            for (int j = 0; j < kActionCount; ++j)
                if (j != rebindIdx_ && s.keys[j] == k) s.keys[j] = s.keys[rebindIdx_];
            s.keys[rebindIdx_] = k;
            input.setBindings(s.keys);
            rebindIdx_ = -1;
        }
        return false;
    }

    if (editId_ < 0 && IsKeyPressed(KEY_ESCAPE)) return true;
    if (editId_ < 0 && IsKeyPressed(KEY_TAB)) { tab_ = (tab_ + 1) % 6; dragId_ = -1; }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        float tw = (L.tabBar.width - 5.f * 6.f * L.s) / 6.f;
        for (int i = 0; i < 6; ++i) {
            Rectangle tr{L.tabBar.x + i * (tw + 6.f * L.s), L.tabBar.y, tw, L.tabBar.height};
            if (hit(tr, m)) { tab_ = i; dragId_ = -1; editId_ = -1; return false; }
        }
        if (hit(L.backBtn, m)) { editId_ = -1; return true; }
    }

    if (tab_ == 0) { // VIDEO
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            float bw = (L.content.width - 3.f * L.vGap) / 4.f;
            for (int i = 0; i < kResCount; ++i) {
                int col = i % 4, row = i / 4;
                Rectangle br{L.content.x + col * (bw + L.vGap), L.vGridY + row * (L.vBtnH + L.vGap), bw, L.vBtnH};
                if (hit(br, m)) { pendingW_ = kRes[i].w; pendingH_ = kRes[i].h; }
            }
        }

        updateSegmentedRow(vRowRect(L, 0), L, 3, pendingMode_);
        updateSliderFloat(vRowRect(L, 1), L, 10, s.fov, 60.f, 110.f, 1.f, dragId_, editId_, editBuf_, false);
        static const int kFps[] = {0, 60, 120, 144, 240};
        int fi = 0; for (int k = 0; k < 5; ++k) if (kFps[k] == s.maxFps) fi = k;
        if (updateSegmentedRow(vRowRect(L, 2), L, 5, fi)) { s.maxFps = kFps[fi]; win.setMaxFps(s.maxFps); }
        if (updateToggleRow(vRowRect(L, 3), L, s.vsync)) win.setVsync(s.vsync);
        updateSegmentedRow(vRowRect(L, 4), L, 3, s.quality);
        updateToggleRow(vRowRect(L, 5), L, s.msaa);
        updateToggleRow(vRowRect(L, 6), L, s.showFps);
        updateColorRow(vRowRect(L, 7), L, 4, s.enemyColor);

        bool dirty = (pendingW_ != s.resW || pendingH_ != s.resH || pendingMode_ != s.displayMode);
        if (dirty && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && hit(L.applyBtn, m)) {
            win.applyDisplay(pendingW_, pendingH_, pendingMode_);
            s.resW = win.windowWidth();
            s.resH = win.windowHeight();
            s.displayMode = win.displayMode();
            s.fullscreen = win.isFullscreen();
            pendingW_ = s.resW;
            pendingH_ = s.resH;
            pendingMode_ = s.displayMode;
        }
    } else if (tab_ == 1) { // AUDIO
        float volPct = s.volume * 100.f;
        if (updateSliderFloat(rowRect(L, 0), L, 20, volPct, 0.f, 100.f, 1.f, dragId_, editId_, editBuf_, false)) {
            s.volume = std::clamp(volPct / 100.f, 0.f, 1.f);
            audio.setVolume(s.volume);
        }
    } else if (tab_ == 2) { // MOUSE (CS2)
        updateSliderFloat(rowRect(L, 0), L, 30, s.sensitivity, 0.10f, 8.00f, 0.05f, dragId_, editId_, editBuf_, true);
        updateSliderFloat(rowRect(L, 1), L, 31, s.zoomSens, 0.20f, 2.00f, 0.05f, dragId_, editId_, editBuf_, true);
        updateToggleRow(rowRect(L, 2), L, s.invertY);
        int aimMode = s.toggleAim ? 1 : 0;
        if (updateSegmentedRow(rowRect(L, 3), L, 2, aimMode)) s.toggleAim = (aimMode == 1);
        int crouchMode = s.toggleCrouch ? 1 : 0;
        if (updateSegmentedRow(rowRect(L, 4), L, 2, crouchMode)) s.toggleCrouch = (crouchMode == 1);
    } else if (tab_ == 3) { // KEYS
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            float colGap = 14.f * L.s;
            float colW = (L.content.width - colGap) * 0.5f;
            for (int i = 0; i < kActionCount; ++i) {
                int col = i / 6, row = i % 6;
                Rectangle kr{L.content.x + col * (colW + colGap), L.content.y + row * (L.rowH + L.gapY), colW, L.rowH};
                if (hit(kr, m)) { rebindIdx_ = i; while (GetKeyPressed() > 0) {} break; }
            }
            if (hit(L.applyBtn, m)) { s.keys = Settings::defaultKeys(); input.setBindings(s.keys); }
        }
    } else if (tab_ == 4) { // CROSSHAIR
        float leftFrac = 0.64f;
        int preset = -1;
        if (updateSegmentedRow(rowRect(L, 0, leftFrac), L, 4, preset)) {
            if (preset == 0) { s.crossSize = 8; s.crossThick = 2; s.crossGap = 3; s.crossColor = 0; s.crossAlpha = 235; s.crossDot = false; s.crossOutline = true; s.crossT = false; s.crossDynamic = true; }
            else if (preset == 1) { s.crossSize = 4; s.crossThick = 1; s.crossGap = 2; s.crossColor = 0; s.crossAlpha = 255; s.crossDot = false; s.crossOutline = true; s.crossT = false; s.crossDynamic = false; }
            else if (preset == 2) { s.crossSize = 0; s.crossThick = 4; s.crossGap = 0; s.crossColor = 2; s.crossAlpha = 255; s.crossDot = true; s.crossOutline = true; s.crossT = false; s.crossDynamic = false; }
            else if (preset == 3) { s.crossSize = 6; s.crossThick = 2; s.crossGap = 2; s.crossColor = 2; s.crossAlpha = 240; s.crossDot = false; s.crossOutline = true; s.crossT = true; s.crossDynamic = false; }
        }
        updateColorRow(rowRect(L, 1, leftFrac), L, 6, s.crossColor);
        float sz = (float)s.crossSize, th = (float)s.crossThick, gp = (float)s.crossGap, al = (float)s.crossAlpha;
        if (updateSliderFloat(rowRect(L, 2, leftFrac), L, 40, sz, 0.f, 20.f, 1.f, dragId_, editId_, editBuf_, false)) s.crossSize = (int)std::lround(sz);
        if (updateSliderFloat(rowRect(L, 3, leftFrac), L, 41, th, 1.f, 6.f, 1.f, dragId_, editId_, editBuf_, false)) s.crossThick = (int)std::lround(th);
        if (updateSliderFloat(rowRect(L, 4, leftFrac), L, 42, gp, -4.f, 12.f, 1.f, dragId_, editId_, editBuf_, false)) s.crossGap = (int)std::lround(gp);
        if (updateSliderFloat(rowRect(L, 5, leftFrac), L, 43, al, 50.f, 255.f, 5.f, dragId_, editId_, editBuf_, false)) s.crossAlpha = (int)std::lround(al);

        float halfW = (L.content.width * leftFrac - 8.f * L.s) * 0.5f;
        Rectangle r6L{L.content.x, L.content.y + 6 * (L.rowH + L.gapY), halfW, L.rowH};
        Rectangle r6R{L.content.x + halfW + 8.f * L.s, r6L.y, halfW, L.rowH};
        Rectangle r7L{L.content.x, L.content.y + 7 * (L.rowH + L.gapY), halfW, L.rowH};
        Rectangle r7R{L.content.x + halfW + 8.f * L.s, r7L.y, halfW, L.rowH};
        updateToggleRow(r6L, L, s.crossDot);
        updateToggleRow(r6R, L, s.crossOutline);
        updateToggleRow(r7L, L, s.crossT);
        updateToggleRow(r7R, L, s.crossDynamic);
    } else if (tab_ == 5) { // GAMEPLAY
        updateSegmentedRow(rowRect(L, 0), L, 3, s.difficulty);
        updateToggleRow(rowRect(L, 1), L, s.showHints);
    }

    return false;
}

void OptionsUI::draw(const Settings& s, const HUD& hud, const HudData& previewHud) const {
    Layout L = makeLayout();
    ui::Panel(L.panel, Color{14, 18, 28, 242}, 0.04f);

    ui::DrawShadow("SETTINGS", (int)(L.panel.x + 20.f * L.s), (int)(L.panel.y + 10.f * L.s), L.fsTitle, ui::kText);
    const char* tip = rebindIdx_ >= 0 ? "Press any key, mouse button or scroll wheel (Esc - cancel)"
                                      : "Drag sliders, scroll wheel, or click numbers to type exact values";
    ui::Draw(tip, (int)(L.panel.x + L.panel.width - 20.f * L.s - ui::Measure(tip, L.fsSm)),
             (int)(L.panel.y + 16.f * L.s), L.fsSm, ui::kTextDim);

    float tw = (L.tabBar.width - 5.f * 6.f * L.s) / 6.f;
    for (int i = 0; i < 6; ++i) {
        Rectangle tr{L.tabBar.x + i * (tw + 6.f * L.s), L.tabBar.y, tw, L.tabBar.height};
        drawBtn(tr, kTabs[i], L.fsSm, i == tab_);
    }

    auto fmtVal = [&](int id, const char* fmtStr, float v, bool isInt = false) -> std::string {
        if (editId_ == id) return editBuf_;
        char b[32];
        if (isInt) std::snprintf(b, sizeof b, fmtStr, (int)std::lround(v));
        else std::snprintf(b, sizeof b, fmtStr, v);
        return b;
    };

    if (tab_ == 0) { // VIDEO
        char resHdr[96];
        std::snprintf(resHdr, sizeof resHdr, "Resolution (active: %dx%d)  -  pick and press APPLY DISPLAY", GetScreenWidth(), GetScreenHeight());
        ui::Draw(resHdr, (int)L.content.x, (int)L.content.y, L.fsSm, ui::kTextDim);

        float bw = (L.content.width - 3.f * L.vGap) / 4.f;
        for (int i = 0; i < kResCount; ++i) {
            int col = i % 4, row = i / 4;
            Rectangle br{L.content.x + col * (bw + L.vGap), L.vGridY + row * (L.vBtnH + L.vGap), bw, L.vBtnH};
            drawBtn(br, kRes[i].label, L.fsSm, kRes[i].w == pendingW_ && kRes[i].h == pendingH_);
        }

        static const char* kDm[] = {"Windowed", "Borderless", "Fullscreen"};
        static const char* kFpsLbl[] = {"Unlim", "60", "120", "144", "240"};
        static const int kFps[] = {0, 60, 120, 144, 240};
        static const char* kQual[] = {"Low", "Medium", "High"};
        int fi = 0; for (int k = 0; k < 5; ++k) if (kFps[k] == s.maxFps) fi = k;

        drawSegmentedRow(vRowRect(L, 0), L, "Display mode", kDm, 3, pendingMode_);
        drawSliderRow(vRowRect(L, 1), L, "Field of View (FOV)", s.fov, 60.f, 110.f, fmtVal(10, "%d", s.fov, true), editId_ == 10);
        drawSegmentedRow(vRowRect(L, 2), L, "Max FPS", kFpsLbl, 5, fi);
        drawToggleRow(vRowRect(L, 3), L, "VSync (caps FPS to monitor Hz)", s.vsync);
        drawSegmentedRow(vRowRect(L, 4), L, "Graphics quality", kQual, 3, s.quality);
        drawToggleRow(vRowRect(L, 5), L, "Anti-aliasing MSAA 4x (restart)", s.msaa);
        drawToggleRow(vRowRect(L, 6), L, "Show FPS counter", s.showFps);
        drawColorRow(vRowRect(L, 7), L, "Enemy outline / color", kEnemyPal, 4, s.enemyColor);

        bool dirty = (pendingW_ != s.resW || pendingH_ != s.resH || pendingMode_ != s.displayMode);
        drawBtn(L.applyBtn, dirty ? "APPLY DISPLAY" : "DISPLAY APPLIED", L.fsSm, false, dirty);
    } else if (tab_ == 1) { // AUDIO
        float volPct = s.volume * 100.f;
        drawSliderRow(rowRect(L, 0), L, "Master volume", volPct, 0.f, 100.f, fmtVal(20, "%d%%", volPct, true), editId_ == 20);
    } else if (tab_ == 2) { // MOUSE
        drawSliderRow(rowRect(L, 0), L, "Sensitivity (CS2 scale)", s.sensitivity, 0.10f, 8.00f, fmtVal(30, "%.2f", s.sensitivity), editId_ == 30);
        drawSliderRow(rowRect(L, 1), L, "Zoom sensitivity ratio", s.zoomSens, 0.20f, 2.00f, fmtVal(31, "%.2f", s.zoomSens), editId_ == 31);
        drawToggleRow(rowRect(L, 2), L, "Invert Y axis", s.invertY);
        static const char* kHT[] = {"Hold", "Toggle"};
        drawSegmentedRow(rowRect(L, 3), L, "Scope / Aim mode", kHT, 2, s.toggleAim ? 1 : 0);
        drawSegmentedRow(rowRect(L, 4), L, "Crouch mode", kHT, 2, s.toggleCrouch ? 1 : 0);
        ui::Draw("CS2 scale (m_yaw = 0.022). Click the number box to type exact sensitivity (e.g. 1.45).",
                 (int)L.content.x, (int)(L.content.y + 5.5f * (L.rowH + L.gapY)), L.fsSm, ui::kTextDim);
    } else if (tab_ == 3) { // KEYS
        float colGap = 14.f * L.s;
        float colW = (L.content.width - colGap) * 0.5f;
        for (int i = 0; i < kActionCount; ++i) {
            int col = i / 6, row = i % 6;
            Rectangle kr{L.content.x + col * (colW + colGap), L.content.y + row * (L.rowH + L.gapY), colW, L.rowH};
            bool active = (rebindIdx_ == i);
            ui::RoundRect(kr, active ? Color{55, 42, 20, 230} : Color{22, 27, 38, 195}, 0.25f);
            ui::RoundLine(kr, active ? ui::kAccent : Color{255, 255, 255, 24}, 1.2f, 0.25f);
            ui::Draw(Settings::actionName(i), (int)(kr.x + 10.f * L.s), (int)(kr.y + (kr.height - L.fsSm) * 0.5f), L.fsSm, ui::kText);
            std::string kn = active ? "Press key..." : Input::keyName(s.keys[i]);
            float kbW = 110.f * L.s;
            Rectangle kb{kr.x + kr.width - kbW - 6.f * L.s, kr.y + 3.f, kbW, kr.height - 6.f};
            drawBtn(kb, kn.c_str(), L.fsSm, active);
        }
        drawBtn(L.applyBtn, "RESET KEYS", L.fsSm, false);
    } else if (tab_ == 4) { // CROSSHAIR
        float leftFrac = 0.64f;
        static const char* kPre[] = {"Classic", "Pro", "Dot", "T-Cross"};
        drawSegmentedRow(rowRect(L, 0, leftFrac), L, "Presets", kPre, 4, -1);
        drawColorRow(rowRect(L, 1, leftFrac), L, "Color", kCrossPal, 6, s.crossColor);
        drawSliderRow(rowRect(L, 2, leftFrac), L, "Length (Size)", (float)s.crossSize, 0.f, 20.f, fmtVal(40, "%d", (float)s.crossSize, true), editId_ == 40);
        drawSliderRow(rowRect(L, 3, leftFrac), L, "Thickness", (float)s.crossThick, 1.f, 6.f, fmtVal(41, "%d", (float)s.crossThick, true), editId_ == 41);
        drawSliderRow(rowRect(L, 4, leftFrac), L, "Gap", (float)s.crossGap, -4.f, 12.f, fmtVal(42, "%d", (float)s.crossGap, true), editId_ == 42);
        drawSliderRow(rowRect(L, 5, leftFrac), L, "Opacity (Alpha)", (float)s.crossAlpha, 50.f, 255.f, fmtVal(43, "%d", (float)s.crossAlpha, true), editId_ == 43);

        float halfW = (L.content.width * leftFrac - 8.f * L.s) * 0.5f;
        Rectangle r6L{L.content.x, L.content.y + 6 * (L.rowH + L.gapY), halfW, L.rowH};
        Rectangle r6R{L.content.x + halfW + 8.f * L.s, r6L.y, halfW, L.rowH};
        Rectangle r7L{L.content.x, L.content.y + 7 * (L.rowH + L.gapY), halfW, L.rowH};
        Rectangle r7R{L.content.x + halfW + 8.f * L.s, r7L.y, halfW, L.rowH};
        drawToggleRow(r6L, L, "Center dot", s.crossDot);
        drawToggleRow(r6R, L, "Outline", s.crossOutline);
        drawToggleRow(r7L, L, "T-style", s.crossT);
        drawToggleRow(r7R, L, "Dynamic", s.crossDynamic);

        float px0 = L.content.x + L.content.width * leftFrac + 14.f * L.s;
        float pw = L.content.width * (1.f - leftFrac) - 14.f * L.s;
        Rectangle pv{px0, L.content.y, pw, L.content.height * 0.78f};
        DrawRectangle((int)pv.x, (int)pv.y, (int)(pv.width * 0.5f), (int)pv.height, Color{186, 178, 162, 255});
        DrawRectangle((int)(pv.x + pv.width * 0.5f), (int)pv.y, (int)(pv.width * 0.5f) + 1, (int)pv.height, Color{24, 28, 36, 255});
        DrawRectangleLinesEx(pv, 2.f, Color{255, 255, 255, 70});
        ui::Draw("PREVIEW", (int)(pv.x + 10.f * L.s), (int)(pv.y + 8.f * L.s), L.fsSm, Color{20, 20, 20, 200});
        hud.drawCrosshair(previewHud, (int)(pv.x + pv.width * 0.5f), (int)(pv.y + pv.height * 0.5f));
    } else if (tab_ == 5) { // GAMEPLAY
        static const char* kDiff[] = {"Easy", "Normal", "Hard"};
        drawSegmentedRow(rowRect(L, 0), L, "Bot difficulty", kDiff, 3, s.difficulty);
        drawToggleRow(rowRect(L, 1), L, "In-game hints", s.showHints);
    }

    drawBtn(L.backBtn, "BACK  [ESC]", L.fsSm, false);
}