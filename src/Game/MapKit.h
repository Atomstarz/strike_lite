#pragma once
// Помощники для построения карт: стены с проёмами, комнаты, окна, лестницы, платформы.
// Друг класса Level — имеет доступ к его закрытым addBox/addBoxY/addStairs.
#include <algorithm>
#include <initializer_list>
#include <vector>
#include "Game/Level.h"

struct MapKit {
    Level& L;
    static constexpr float H = Level::kHalfSize;
    explicit MapKit(Level& l) : L(l) {}

    using V3 = glm::vec3;
    using Gaps = std::initializer_list<float>;   // пары «от, до» по возрастанию

    // ---- базовые боксы ----
    void box(float cx, float cz, float sx, float sz, float h, Mat m, V3 c) { L.addBox(cx, cz, sx, sz, h, m, c); }
    void boxY(float x0, float y0, float z0, float x1, float y1, float z1, Mat m, V3 c) { L.addBoxY(x0, y0, z0, x1, y1, z1, m, c); }
    void platform(float x0, float z0, float x1, float z1, float h, Mat m, V3 c) { boxY(x0, 0.f, z0, x1, h, z1, m, c); }
    void pillar(float cx, float cz, float s, float h, Mat m, V3 c) { box(cx, cz, s, s, h, m, c); }
    void wallZ(float z, float x0, float x1, float th, float h, Mat m, V3 c) { boxY(x0, 0.f, z - th / 2, x1, h, z + th / 2, m, c); }   // вдоль X
    void wallX(float x, float z0, float z1, float th, float h, Mat m, V3 c) { boxY(x - th / 2, 0.f, z0, x + th / 2, h, z1, m, c); }   // вдоль Z

    // ---- стены с проёмами (над проёмом — перемычка от lintelY) ----
    void gapsZ(float z, float x0, float x1, Gaps gaps, float th, float h, Mat m, V3 c, float lintelY) {
        std::vector<float> g(gaps); float cur = x0;
        for (size_t i = 0; i + 1 < g.size(); i += 2) {
            if (g[i] > cur) wallZ(z, cur, g[i], th, h, m, c);
            if (h > lintelY) boxY(g[i], lintelY, z - th / 2, g[i + 1], h, z + th / 2, m, c);
            cur = g[i + 1];
        }
        if (x1 > cur) wallZ(z, cur, x1, th, h, m, c);
    }
    void gapsX(float x, float z0, float z1, Gaps gaps, float th, float h, Mat m, V3 c, float lintelY) {
        std::vector<float> g(gaps); float cur = z0;
        for (size_t i = 0; i + 1 < g.size(); i += 2) {
            if (g[i] > cur) wallX(x, cur, g[i], th, h, m, c);
            if (h > lintelY) boxY(x - th / 2, lintelY, g[i], x + th / 2, h, g[i + 1], m, c);
            cur = g[i + 1];
        }
        if (z1 > cur) wallX(x, cur, z1, th, h, m, c);
    }

    // ---- окна: низ до 1.0 м, верх от 2.2 м (прыгнуть в окно можно, боты обходят) ----
    void windowZ(float z, float x0, float x1, float th, float h, Mat m, V3 c) {
        boxY(x0, 0.f, z - th / 2, x1, 1.0f, z + th / 2, m, c); boxY(x0, 2.2f, z - th / 2, x1, h, z + th / 2, m, c); }
    void windowX(float x, float z0, float z1, float th, float h, Mat m, V3 c) {
        boxY(x - th / 2, 0.f, z0, x + th / 2, 1.0f, z1, m, c); boxY(x - th / 2, 2.2f, z0, x + th / 2, h, z1, m, c); }

    // ---- комната: стены по периметру с проёмами на каждой стороне, опциональная крыша ----
    struct Doors { std::vector<float> n, s, w, e; };   // n/s — диапазоны по X, w/e — диапазоны по Z
    void room(float x0, float z0, float x1, float z1, float th, float h, Mat m, V3 c, float lintelY, const Doors& d,
              bool roof = false, V3 roofCol = V3(80, 84, 92)) {
        sideZ(z0, x0, x1, d.n, th, h, m, c, lintelY); sideZ(z1, x0, x1, d.s, th, h, m, c, lintelY);
        sideX(x0, z0, z1, d.w, th, h, m, c, lintelY); sideX(x1, z0, z1, d.e, th, h, m, c, lintelY);
        if (roof) boxY(x0 - th / 2, h, z0 - th / 2, x1 + th / 2, h + 0.4f, z1 + th / 2, Mat::Concrete, roofCol);
    }

    // ---- лестницы: шаг 0.4 м, глубина 0.75 м ----
    void stairsZ(float x0, float x1, float zStart, float dirZ, int steps, Mat m, V3 c) { L.addStairs(x0, x1, zStart, dirZ, steps, m, c); }
    void stairsX(float z0, float z1, float xStart, float dirX, int steps, Mat m, V3 c) {
        const float run = 0.75f, rise = 0.4f, xEnd = xStart + dirX * steps * run;
        for (int i = 0; i < steps; ++i) {
            float xi = xStart + dirX * i * run;
            boxY(std::min(xi, xEnd), 0.f, z0, std::max(xi, xEnd), rise * (float)(i + 1), z1, m, c);
        }
    }

    // ---- общее ----
    void outer(Mat m, V3 c, float h = 5.f) {
        wallZ(-H - 0.5f, -H - 1, H + 1, 1, h, m, c); wallZ(H + 0.5f, -H - 1, H + 1, 1, h, m, c);
        wallX(-H - 0.5f, -H, H, 1, h, m, c);         wallX(H + 0.5f, -H, H, 1, h, m, c);
    }
    // Ядро (режим «Защита базы»): добавлять ПОСЛЕДНИМ
    void core(float cx, float cz, V3 c = V3(88, 102, 116)) { box(cx, cz, 2, 2, 2.4f, Mat::Metal, c); L.coreIdx_ = (int)L.boxes_.size() - 1; }
    void spawns(float atkX0, float atkDx, float atkZ, float defX0, float defDx, float defZ) {
        for (int i = 0; i < 5; ++i) { L.atkSpawn[i] = {atkX0 + atkDx * i, 0.f, atkZ}; L.defSpawn[i] = {defX0 + defDx * i, 0.f, defZ}; }
    }
    void zones(V3 a, float ra, V3 b, float rb, V3 push, float rp) {
        L.siteA = {{a.x, 0.f, a.z}, ra}; L.siteB = {{b.x, 0.f, b.z}, rb}; L.pushZone = {{push.x, 0.f, push.z}, rp};
    }
    void holds(const V3 (&defuse)[5], const V3 (&push)[5], const V3 (&coreHold)[5], const V3 (&atkCore)[3]) {
        for (int i = 0; i < 5; ++i) { L.holdDefuse[i] = defuse[i]; L.holdPush[i] = push[i]; L.holdCore[i] = coreHold[i]; }
        for (int i = 0; i < 3; ++i) L.atkCore[i] = atkCore[i];
    }
    void atmosphere(V3 sun, V3 fogRgb, V3 skyTopRgb, float fogNear, float fogFar) {
        L.atm.sun = sun; L.atm.fog = fogRgb / 255.f; L.atm.skyTop = skyTopRgb / 255.f; L.atm.fogRange = {fogNear, fogFar};
    }

private:
    void sideZ(float z, float x0, float x1, const std::vector<float>& g, float th, float h, Mat m, V3 c, float li) {
        std::vector<float> v = g; float cur = x0;
        for (size_t i = 0; i + 1 < v.size(); i += 2) {
            if (v[i] > cur) wallZ(z, cur, v[i], th, h, m, c);
            if (h > li) boxY(v[i], li, z - th / 2, v[i + 1], h, z + th / 2, m, c);
            cur = v[i + 1];
        }
        if (x1 > cur) wallZ(z, cur, x1, th, h, m, c);
    }
    void sideX(float x, float z0, float z1, const std::vector<float>& g, float th, float h, Mat m, V3 c, float li) {
        std::vector<float> v = g; float cur = z0;
        for (size_t i = 0; i + 1 < v.size(); i += 2) {
            if (v[i] > cur) wallX(x, cur, v[i], th, h, m, c);
            if (h > li) boxY(x - th / 2, li, v[i], x + th / 2, h, v[i + 1], m, c);
            cur = v[i + 1];
        }
        if (z1 > cur) wallX(x, cur, z1, th, h, m, c);
    }
};
