#include "UI/Menu.h"
#include <algorithm>
#include <cmath>
#include "UI/Theme.h"

static Rectangle itemRect(int i, int n) {
    float W = (float)GetScreenWidth(), H = (float)GetScreenHeight();
    float top = n > 5 ? 0.30f : 0.42f;
    float step = std::min(H * 0.094f, H * (0.96f - top) / (float)n);
    float h = step * 0.82f, w = std::max(W * 0.34f, 320.f);
    return {(W - w) / 2.f, H * top + i * step, w, h};
}

int Menu::update() {
    int n = (int)items.size();
    if (n == 0) return -1;
    selected = std::clamp(selected, 0, n - 1);
    Vector2 m = GetMousePosition();
    if (m.x != mx_ || m.y != my_) {              // выбор мышью только при её движении
        for (int i = 0; i < n; ++i)
            if (CheckCollisionPointRec(m, itemRect(i, n))) selected = i;
        mx_ = m.x; my_ = m.y;
    }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) selected = (selected + 1) % n;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) selected = (selected + n - 1) % n;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) return selected;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(m, itemRect(selected, n))) return selected;
    return -1;
}

void Menu::draw(const std::string& title, const std::string& subtitle) const {
    int W = GetScreenWidth(), H = GetScreenHeight();
    int n = (int)items.size();
    float dt = GetFrameTime();
    if ((int)anim_.size() != n) anim_.assign((size_t)n, 0.f);

    // Заголовок с мягким свечением
    int tf = (int)(H * 0.095f), sf = (int)(H * 0.032f);
    int tw = ui::Measure(title.c_str(), tf), ty = (int)(H * 0.12f);
    for (int g = 3; g >= 1; --g) ui::Draw(title.c_str(), (W - tw) / 2 - g, ty - g, tf, Color{245, 160, 40, (unsigned char)(18 * g)});
    ui::DrawShadow(title.c_str(), (W - tw) / 2, ty, tf, ui::kText);
    if (!subtitle.empty())
        ui::Draw(subtitle.c_str(), (W - ui::Measure(subtitle.c_str(), sf)) / 2, ty + tf + 6, sf, ui::kTextDim);

    // Панель под пунктами
    Rectangle first = itemRect(0, n), last = itemRect(n - 1, n);
    float pad = H * 0.025f;
    ui::Panel(Rectangle{first.x - pad, first.y - pad, first.width + 2 * pad, last.y + last.height - first.y + 2 * pad}, Color{12, 16, 24, 150}, 0.08f);

    for (int i = 0; i < n; ++i) {
        float target = (i == selected) ? 1.f : 0.f;
        anim_[i] += (target - anim_[i]) * std::min(1.f, 14.f * dt);           // плавное наведение
        float a = anim_[i];
        Rectangle r = itemRect(i, n);
        r.x -= a * 6; r.width += a * 12; r.y -= a * 1.5f; r.height += a * 3;
        Color fill = Color{(unsigned char)(34 + a * 211), (unsigned char)(40 + a * 120), (unsigned char)(52 - a * 12), (unsigned char)(210 + a * 45)};
        ui::RoundRect(Rectangle{r.x + 2, r.y + 4, r.width, r.height}, Color{0, 0, 0, (unsigned char)(70 + a * 40)}, 0.45f);
        ui::RoundRect(r, fill, 0.45f);
        ui::RoundLine(r, Color{255, 255, 255, (unsigned char)(26 + a * 90)}, 1.5f, 0.45f);
        int itf = (int)std::min(H * 0.036f, r.height * 0.52f);
        Color tc = a > 0.5f ? Color{22, 20, 18, 255} : ui::kText;
        ui::Draw(items[i].c_str(), (int)(r.x + (r.width - ui::Measure(items[i].c_str(), itf)) / 2), (int)(r.y + (r.height - itf) / 2 - 1), itf, tc);
    }
}
