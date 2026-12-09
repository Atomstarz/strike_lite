#include "UI/HUD.h"
#include <algorithm>
#include <cmath>
#include "raylib.h"
#include "UI/Theme.h"

static const Color kCross[6] = {{0, 255, 120, 230}, {255, 60, 60, 230}, {0, 220, 255, 230},
                                {255, 230, 60, 230}, {255, 255, 255, 230}, {255, 80, 255, 230}};
static const Color kEnemy[4] = {{255, 50, 40, 255}, {255, 140, 20, 255}, {235, 60, 235, 255}, {255, 235, 40, 255}};
static const Color kAlly{80, 180, 255, 255};

const char* HUD::crosshairColorName(int i) {
    static const char* n[] = {"Green", "Red", "Cyan", "Yellow", "White", "Magenta"};
    return n[std::clamp(i, 0, 5)];
}
const char* HUD::enemyColorName(int i) {
    static const char* n[] = {"Red", "Orange", "Magenta", "Yellow"};
    return n[std::clamp(i, 0, 3)];
}

static void txt(const char* s, int x, int y, int size, Color c) {
    ui::DrawShadow(s, x, y, size, c);
}
static void ctxt(const std::string& s, int cx, int y, int size, Color c) { txt(s.c_str(), cx - ui::Measure(s.c_str(), size) / 2, y, size, c); }

void HUD::reset() { hitT_ = 0.f; hurts_.clear(); }
void HUD::update(float dt) {
    hitT_ = std::max(0.f, hitT_ - dt);
    for (auto& h : hurts_) h.life -= dt;
    hurts_.erase(std::remove_if(hurts_.begin(), hurts_.end(), [](const Hurt& h) { return h.life <= 0.f; }), hurts_.end());
}
void HUD::onHit(bool head, bool kill, bool wallbang) { hitT_ = 0.25f; hitHead_ = head; hitKill_ = kill; hitWall_ = wallbang; }
void HUD::onHurt(float relAngle) { hurts_.push_back({relAngle, 0.9f}); }

void HUD::drawCrosshair(const HudData& d, int cx, int cy) const {
    float s = GetScreenHeight() / 720.f;
    int gap = (int)std::lround((d.chDynamic ? d.spreadPx : 0.f) + d.chGap * s);
    int len = d.chSize > 0 ? std::max(1, (int)std::lround(d.chSize * s)) : 0;
    int th  = std::max(1, (int)std::lround(d.chThick * s));
    unsigned char a = (unsigned char)std::clamp(d.chAlpha, 50, 255);
    Color c = kCross[std::clamp(d.chColor, 0, 5)];
    c.a = a;
    Color o{0, 0, 0, (unsigned char)std::min<int>(220, a)};
    auto bar = [&](int x, int y, int w, int h) {
        if (d.chOutline) DrawRectangle(x - 1, y - 1, w + 2, h + 2, o);
        DrawRectangle(x, y, w, h, c);
    };
    if (len > 0) {
        bar(cx - gap - len, cy - th / 2, len, th);
        bar(cx + gap,       cy - th / 2, len, th);
        if (!d.chT) bar(cx - th / 2, cy - gap - len, th, len);
        bar(cx - th / 2, cy + gap, th, len);
    }
    if (d.chDot) {
        int ds = std::max(2, th);
        bar(cx - ds / 2, cy - ds / 2, ds, ds);
    }
}

void HUD::draw(const HudData& d) const {
    const int W = GetScreenWidth(), H = GetScreenHeight(), cx = W / 2, cy = H / 2;
    const float s = H / 720.f;
    const int fs = (int)(24 * s), fsBig = (int)(38 * s), fsSm = (int)(18 * s);
    const Color enemyCol = kEnemy[std::clamp(d.enemyColor, 0, 3)];

    // --- Указатели направления урона (дуги вокруг прицела) ---
    for (const auto& h : hurts_) {
        float r = H * 0.16f;
        unsigned char a = (unsigned char)(std::min(h.life / 0.9f, 1.f) * 230.f);
        for (float t = -0.35f; t < 0.35f; t += 0.07f) {
            float a0 = h.rel + t, a1 = h.rel + t + 0.07f;
            DrawLineEx({cx + r * std::sin(a0), cy - r * std::cos(a0)}, {cx + r * std::sin(a1), cy - r * std::cos(a1)}, 7.f * s, Color{255, 40, 40, a});
        }
    }

    // --- Прицел / оптика ---
    if (!d.dead) {
        if (d.scopeAmt > 0.7f) {
            float r = H * 0.42f;
            DrawRing({(float)cx, (float)cy}, r, std::hypot((float)W, (float)H) / 2.f + 10.f, 0.f, 360.f, 72, BLACK);
            DrawRectangle(cx - (int)r, cy - 1, (int)(2 * r), 2, BLACK);
            DrawRectangle(cx - 1, cy - (int)r, 2, (int)(2 * r), BLACK);
        } else drawCrosshair(d, cx, cy);
    }
    if (hitT_ > 0.f) {
        Color hc = hitKill_ ? Color{255, 40, 40, 255} : (hitHead_ ? Color{255, 160, 0, 255} : (hitWall_ ? Color{140, 200, 255, 255} : Color{255, 255, 255, 255}));   // голубой — попадание сквозь стену
        float a = 7 * s, b = (hitKill_ ? 16 : 12) * s;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sy = -1; sy <= 1; sy += 2)
                DrawLineEx({cx + sx * a, cy + sy * a}, {cx + sx * b, cy + sy * b}, 2.f * s, hc);
    }

    // --- Маркеры: союзники, зоны, бомба, ядро ---
    for (const auto& m : d.markers) {
        int x = (int)m.x, y = (int)m.y;
        if (m.kind == 0) { ctxt(m.label, x, y - fsSm, fsSm, kAlly); DrawTriangle({m.x - 5 * s, m.y}, {m.x + 5 * s, m.y}, {m.x, m.y + 8 * s}, kAlly); }
        else {
            Color c = m.kind == 2 ? Color{255, 70, 70, 255} : (m.kind == 3 ? Color{255, 200, 60, 255} : Color{255, 210, 60, 255});
            DrawCircle(x, y, 16 * s, Color{10, 14, 22, 190});
            DrawCircleLines(x, y, 16 * s, c); DrawCircleLines(x, y, 15 * s, Fade(c, 0.5f));
            ctxt(m.label, x, y - (int)(11 * s), (int)(22 * s), c);
            if (m.frac >= 0.f) { ui::Round(x - (int)(20 * s), y + (int)(20 * s), (int)(40 * s), (int)(6 * s), Color{0, 0, 0, 170}, 0.5f);
                                 ui::Round(x - (int)(20 * s), y + (int)(20 * s), std::max((int)(6 * s), (int)(40 * s * std::clamp(m.frac, 0.f, 1.f))), (int)(6 * s), c, 0.5f); }
        }
    }

    // --- Верх: режим, счёт, таймер, живые ---
    txt(d.modeName.c_str(), (int)(20 * s), (int)(14 * s), fs, WHITE);
    txt(TextFormat("Round %d  (first to %d)", d.roundNo, d.roundsToWin), (int)(20 * s), (int)(14 * s) + fs + 2, fsSm, LIGHTGRAY);
    {
        Color atkC = Color{255, 170, 60, 255}, defC = Color{90, 170, 255, 255};
        int bw = (int)(260 * s), bh = (int)(46 * s), bx = cx - bw / 2, by = (int)(8 * s);
        ui::Panel(Rectangle{(float)bx, (float)by, (float)bw, (float)bh}, Color{10, 14, 22, 190}, 0.3f);
        ui::Round(bx + (int)(4 * s), by + (int)(8 * s), (int)(5 * s), bh - (int)(16 * s), atkC, 0.5f);
        ui::Round(bx + bw - (int)(9 * s), by + (int)(8 * s), (int)(5 * s), bh - (int)(16 * s), defC, 0.5f);
        txt(TextFormat("%d", d.scoreAtk), bx + (int)(22 * s), by + (int)(5 * s), fsBig, atkC);
        std::string sc = TextFormat("%d", d.scoreDef);
        txt(sc.c_str(), bx + bw - (int)(22 * s) - ui::Measure(sc.c_str(), fsBig), by + (int)(5 * s), fsBig, defC);
        int sec = (int)std::ceil(std::max(0.f, d.timeLeft));
        std::string t = TextFormat("%d:%02d", sec / 60, sec % 60);
        ctxt(t, cx, by + (int)(5 * s), fsBig, (sec <= 15 && d.phase == 1) ? Color{255, 70, 70, 255} : WHITE);
        ctxt("ATK", bx + (int)(52 * s), by + bh + 2, fsSm, atkC);
        ctxt("DEF", bx + bw - (int)(52 * s), by + bh + 2, fsSm, defC);
        ctxt(TextFormat("%d  alive  %d", d.playerAttack ? d.alliesAlive : d.enemiesAlive, d.playerAttack ? d.enemiesAlive : d.alliesAlive),
             cx, by + bh + 2, fsSm, LIGHTGRAY);
        int yy = by + bh + fsSm + 6;
        if (d.bombPlanted) {
            int bs = (int)std::ceil(std::max(0.f, d.bombTime));
            bool on = std::fmod(GetTime(), 0.6) < 0.35;
            ctxt(TextFormat("BOMB  0:%02d", bs), cx, yy, fs, on ? Color{255, 60, 60, 255} : Color{200, 200, 200, 255});
            yy += fs + 4;
        }
        if (d.objFrac >= 0.f) {                               // захват зоны / здоровье ядра
            int ow = (int)(220 * s), oh = (int)(10 * s);
            Color oc = d.objGood ? Color{90, 220, 120, 255} : Color{255, 90, 70, 255};
            ui::Round(cx - ow / 2, yy, ow, oh, Color{0, 0, 0, 170}, 0.5f);
            ui::Round(cx - ow / 2, yy, std::max(oh, (int)(ow * std::clamp(d.objFrac, 0.f, 1.f))), oh, oc, 0.5f);
            ctxt(d.objLabel, cx, yy + oh + 2, fsSm, WHITE);
        }
    }

    // --- Лента убийств ---
    {
        int y = (int)(14 * s);
        for (const auto& f : d.feed) {
            Color c = f.kind == 1 ? kAlly : (f.kind == 2 ? enemyCol : WHITE);
            int w = ui::Measure(f.text.c_str(), fsSm);
            ui::Round(W - w - (int)(28 * s), y - 3, w + (int)(20 * s), fsSm + 10, Color{10, 14, 22, 150}, 0.5f);
            txt(f.text.c_str(), W - w - (int)(20 * s), y, fsSm, c);
            y += fsSm + 8;
        }
    }

    // --- Низ слева: HP, броня, деньги ---
    int bx = (int)(24 * s), by = H - (int)(60 * s), bw = (int)(260 * s), bh = (int)(26 * s);
    float k = std::clamp(d.hp / 100.f, 0.f, 1.f);
    ui::Panel(Rectangle{(float)bx, (float)by, (float)bw, (float)bh}, Color{10, 14, 22, 190}, 0.5f);
    ui::Round(bx + 3, by + 3, std::max(bh - 6, (int)((bw - 6) * k)), bh - 6, Color{(unsigned char)(255 * (1 - k)), (unsigned char)(200 * k + 30), 40, 235}, 0.5f);
    txt(TextFormat("HP %d", (int)std::ceil(d.hp)), bx + (int)(8 * s), by + (int)(2 * s), fs, WHITE);
    if (d.armor > 0) txt(TextFormat("ARMOR %d", d.armor), bx, by - fs - 4, fs, Color{120, 190, 255, 255});
    txt(TextFormat("$ %d", d.money), bx + bw + (int)(14 * s), by + (int)(2 * s), fs, Color{120, 230, 120, 255});
    if (d.kit) txt("KIT", bx + bw + (int)(14 * s), by - fs - 4, fsSm, Color{255, 220, 100, 255});

    // --- Низ справа: патроны ---
    const char* ammo = d.melee ? "--" : TextFormat("%d / %d", d.ammo, d.reserve);
    txt(ammo, W - ui::Measure(ammo, fsBig) - (int)(30 * s), H - (int)(70 * s), fsBig, d.ammo == 0 && !d.melee ? Color{255, 80, 80, 255} : WHITE);
    txt(d.weapon.c_str(), W - ui::Measure(d.weapon.c_str(), fs) - (int)(30 * s), H - (int)(100 * s), fs, LIGHTGRAY);
    if (d.reloading) {
        ctxt("RELOADING", cx, cy + (int)(80 * s), fs, YELLOW);
        int rw = (int)(200 * s);
        ui::Round(cx - rw / 2, cy + (int)(112 * s), rw, (int)(9 * s), Color{0, 0, 0, 150}, 0.5f);
        ui::Round(cx - rw / 2, cy + (int)(112 * s), std::max((int)(9 * s), (int)(rw * d.reloadProgress)), (int)(9 * s), YELLOW, 0.5f);
    }

    // --- Прогресс установки / разминирования ---
    if (d.bar >= 0.f) {
        int bw2 = (int)(300 * s), bh2 = (int)(16 * s), by2 = cy + (int)(140 * s);
        ui::Panel(Rectangle{(float)(cx - bw2 / 2), (float)by2, (float)bw2, (float)bh2}, Color{10, 14, 22, 190}, 0.5f);
        ui::Round(cx - bw2 / 2 + 2, by2 + 2, std::max(bh2 - 4, (int)((bw2 - 4) * std::clamp(d.bar, 0.f, 1.f))), bh2 - 4, Color{255, 210, 60, 255}, 0.5f);
        ctxt(d.barLabel, cx, by2 - fs - 2, fs, WHITE);
    }

    // --- Баннер (отсчёт / итог раунда), подсказка, причина смерти ---
    if (!d.banner.empty()) {
        ctxt(d.banner, cx, (int)(H * 0.26f), (int)(64 * s), WHITE);
        if (!d.subBanner.empty()) ctxt(d.subBanner, cx, (int)(H * 0.26f) + (int)(72 * s), fs, LIGHTGRAY);
    }
    if (d.dead && !d.deathInfo.empty()) {
        ctxt("YOU DIED", cx, (int)(H * 0.60f), fsBig, Color{255, 80, 80, 255});
        ctxt(d.deathInfo, cx, (int)(H * 0.60f) + fsBig + 6, fs, WHITE);
        ctxt("Hold Space to fast-forward the round", cx, (int)(H * 0.60f) + fsBig + fs + 14, fsSm, LIGHTGRAY);
    }
    if (!d.hint.empty()) {
        int w = ui::Measure(d.hint.c_str(), fs);
        ui::Round(cx - w / 2 - 16, H - (int)(56 * s), w + 32, fs + 14, Color{10, 14, 22, 170}, 0.5f);
        txt(d.hint.c_str(), cx - w / 2, H - (int)(49 * s), fs, WHITE);
    }
}
