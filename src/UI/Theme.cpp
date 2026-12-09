#include "UI/Theme.h"
#include <algorithm>
#include <vector>

namespace ui {
namespace {
Font g_font{};
bool g_loaded = false;
const int kBaseSize = 64;       // растр шрифта крупный: при уменьшении выглядит гладко
}

void Init() {
    if (!FileExists("assets/fonts/DejaVuSans-Bold.ttf")) { g_font = GetFontDefault(); return; }
    // Латиница + Latin-1 + кириллица + типографика
    std::vector<int> cps;
    for (int c = 32; c < 127; ++c) cps.push_back(c);
    for (int c = 160; c < 256; ++c) cps.push_back(c);
    for (int c = 0x401; c <= 0x451; ++c) cps.push_back(c);
    for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x00D7}) cps.push_back(c);
    g_font = LoadFontEx("assets/fonts/DejaVuSans-Bold.ttf", kBaseSize, cps.data(), (int)cps.size());
    if (g_font.texture.id == 0) { g_font = GetFontDefault(); return; }
    GenTextureMipmaps(&g_font.texture);
    SetTextureFilter(g_font.texture, TEXTURE_FILTER_TRILINEAR);
    g_loaded = true;
}

void Shutdown() {
    if (g_loaded) UnloadFont(g_font);
    g_loaded = false;
}

void Draw(const char* text, int x, int y, int size, Color c) {
    DrawTextEx(g_font, text, Vector2{(float)x, (float)y}, (float)size, size * 0.02f, c);
}

void DrawShadow(const char* text, int x, int y, int size, Color c) {
    int o = std::max(1, size / 14);
    Draw(text, x + o, y + o, size, Color{0, 0, 0, 150});
    Draw(text, x, y, size, c);
}

int Measure(const char* text, int size) {
    return (int)MeasureTextEx(g_font, text, (float)size, size * 0.02f).x;
}

void RoundRect(Rectangle r, Color c, float roundness) { DrawRectangleRounded(r, roundness, 10, c); }
void Round(int x, int y, int w, int h, Color c, float roundness) { RoundRect(Rectangle{(float)x, (float)y, (float)w, (float)h}, c, roundness); }
void RoundLine(Rectangle r, Color c, float thick, float roundness) { DrawRectangleRoundedLines(r, roundness, 10, thick, c); }

void Panel(Rectangle r, Color fill, float roundness) {
    RoundRect(Rectangle{r.x + 4, r.y + 6, r.width, r.height}, Color{0, 0, 0, 90}, roundness);   // тень
    RoundRect(r, fill, roundness);
    RoundLine(r, Color{255, 255, 255, 28}, 1.5f, roundness);
}

} // namespace ui
