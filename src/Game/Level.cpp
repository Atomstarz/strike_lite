#include "Game/Level.h"
#include <algorithm>
#include "Math/Rng.h"

void Level::addBox(float cx, float cz, float sx, float sz, float h, Mat m, glm::vec3 color) {
    boxes_.push_back({{{cx - sx / 2, 0.f, cz - sz / 2}, {cx + sx / 2, h, cz + sz / 2}}, color, m});
}
void Level::addBoxY(float x0, float y0, float z0, float x1, float y1, float z1, Mat m, glm::vec3 color) {
    boxes_.push_back({{{x0, y0, z0}, {x1, y1, z1}}, color, m});
}
// Лестница: шаг 0.4 м (авто-подъём до 0.45 м), глубина 0.75 м; поднимается в сторону dirZ (+1/-1).
void Level::addStairs(float x0, float x1, float zStart, float dirZ, int steps, Mat m, glm::vec3 color) {
    const float run = 0.75f, rise = 0.4f;
    float zEnd = zStart + dirZ * steps * run;
    for (int i = 0; i < steps; ++i) {
        float zi = zStart + dirZ * i * run;
        addBoxY(x0, 0.f, std::min(zi, zEnd), x1, rise * (float)(i + 1), std::max(zi, zEnd), m, color);
    }
}

Level::Level(int mapId) {
    if (mapId == 1) buildBastion(); else if (mapId == 2) buildEquinox(); else buildCity();
}

void Level::buildCity() {
    // Палитра: приглушённые «городские» цвета; материал определяет вид и простреливание
    const glm::vec3 CON(98, 106, 120), CONd(78, 86, 100), PLA(180, 168, 144), PLA2(154, 122, 104),
        WOOD(162, 118, 70), WOODd(124, 90, 56), MET(88, 102, 116),
        CRED(154, 66, 54), CBLU(62, 96, 146), CGRN(68, 118, 88), CYEL(192, 152, 54);
    const float H = kHalfSize;
    const Mat C = Mat::Concrete, P = Mat::Plaster, W = Mat::Wood, M = Mat::Metal;
    auto B  = [&](float cx, float cz, float sx, float sz, float h, Mat m, glm::vec3 c) { addBox(cx, cz, sx, sz, h, m, c); };
    auto BY = [&](float x0, float y0, float z0, float x1, float y1, float z1, Mat m, glm::vec3 c) { addBoxY(x0, y0, z0, x1, y1, z1, m, c); };
    auto WZ = [&](float z, float x0, float x1, float th, float h, Mat m, glm::vec3 c) { addBoxY(x0, 0.f, z - th / 2, x1, h, z + th / 2, m, c); };   // стена вдоль X
    auto WX = [&](float x, float z0, float z1, float th, float h, Mat m, glm::vec3 c) { addBoxY(x - th / 2, 0.f, z0, x + th / 2, h, z1, m, c); };   // стена вдоль Z
    auto LINT_Z = [&](float z, float x0, float x1, float th, glm::vec3 c) { addBoxY(x0, 2.5f, z - th / 2, x1, 4.f, z + th / 2, P, c); };       // перемычка над дверью (вдоль X)
    auto LINT_X = [&](float x, float z0, float z1, float th, glm::vec3 c) { addBoxY(x - th / 2, 2.5f, z0, x + th / 2, 4.f, z1, P, c); };       // перемычка над дверью (вдоль Z)
    auto WIN_X = [&](float x, float z0, float z1, float th, glm::vec3 c) {                                                                      // окно: низ 1.0 м, верх от 2.4 м
        addBoxY(x - th / 2, 0.f, z0, x + th / 2, 1.0f, z1, P, c); addBoxY(x - th / 2, 2.4f, z0, x + th / 2, 4.f, z1, P, c); };
    auto ROOF = [&](float x0, float z0, float x1, float z1, glm::vec3 c) { addBoxY(x0, 3.6f, z0, x1, 4.0f, z1, P, c); };

    // ===== Внешние стены =====
    WZ(-H - 0.5f, -H - 1, H + 1, 1, 5.f, C, CONd);  WZ(H + 0.5f, -H - 1, H + 1, 1, 5.f, C, CONd);
    WX(-H - 0.5f, -H, H, 1, 5.f, C, CONd);          WX(H + 0.5f, -H, H, 1, 5.f, C, CONd);

    // ===== ЮГ: площадь атаки и боковые коридоры =====
    B(-26, 22, 10, 12, 4.5f, P, PLA2);  B(26, 22, 10, 12, 4.5f, P, PLA);          // угловые здания
    WZ(17, -12, -6.5f, 1, 3.5f, C, CON); WZ(17, 6.5f, 12, 1, 3.5f, C, CON);       // ворота на улицу: три прохода между колоннами
    B(-2.25f, 17, 1, 1, 4.f, C, CON);    B(2.25f, 17, 1, 1, 4.f, C, CON);
    WX(-12, 18, 22, 0.8f, 3.5f, C, CON); WX(-12, 26, 32, 0.8f, 3.5f, C, CON);    // стены площади с проходами в коридоры
    WX(12, 18, 22, 0.8f, 3.5f, C, CON);  WX(12, 26, 32, 0.8f, 3.5f, C, CON);
    B(-8, 21, 2.6f, 1.2f, 1.2f, W, WOOD); B(8, 21, 2.6f, 1.2f, 1.2f, W, WOOD); B(0, 21.5f, 1.6f, 1.6f, 1.0f, W, WOODd);
    B(-19.8f, 29, 2.4f, 6, 2.6f, M, CBLU); B(-14, 18, 1.6f, 1.6f, 1.4f, W, WOOD);  // западный коридор
    B(19.8f, 22, 2.4f, 6, 2.6f, M, CYEL);  B(14.5f, 29, 1.6f, 1.6f, 1.4f, W, WOODd); // восточный коридор

    // ===== ЗДАНИЯ-СОЕДИНИТЕЛИ вдоль улицы (запад/восток), с дверями и крышей =====
    // Западное: x[-17,-10], z[-6,12]; двери на западе z[0,3] и на востоке z[6,9]
    WX(-17, -6, 0, 0.5f, 4.f, P, PLA2); WX(-17, 3, 12, 0.5f, 4.f, P, PLA2); LINT_X(-17, 0, 3, 0.5f, PLA2);
    WX(-10, -6, 6, 0.5f, 4.f, P, PLA2); WX(-10, 9, 12, 0.5f, 4.f, P, PLA2); LINT_X(-10, 6, 9, 0.5f, PLA2);
    WZ(-6, -17, -10, 0.5f, 4.f, P, PLA2); WZ(12, -17, -10, 0.5f, 4.f, P, PLA2);
    ROOF(-17.25f, -6.25f, -9.75f, 12.25f, PLA2);
    B(-14.5f, -3, 2, 2, 1.2f, W, WOOD); B(-12, 10, 3, 1, 1.0f, W, WOODd); WZ(4, -17, -13.2f, 0.3f, 3.6f, P, PLA);
    // Восточное: x[10,17], z[-6,12]; двери на западе z[3,6] и на востоке z[7,10]; окно на юге
    WX(10, -6, 3, 0.5f, 4.f, P, PLA); WX(10, 6, 12, 0.5f, 4.f, P, PLA); LINT_X(10, 3, 6, 0.5f, PLA);
    WX(17, -6, 7, 0.5f, 4.f, P, PLA); WX(17, 10, 12, 0.5f, 4.f, P, PLA); LINT_X(17, 7, 10, 0.5f, PLA);
    WZ(-6, 10, 17, 0.5f, 4.f, P, PLA);
    WZ(12, 10, 17, 0.5f, 4.f, P, PLA);
    ROOF(9.75f, -6.25f, 17.25f, 12.25f, PLA);
    B(13.5f, 9, 2, 2, 1.2f, W, WOOD); B(13, -3, 3, 1, 1.0f, W, WOODd); WZ(1, 14, 17, 0.3f, 3.6f, P, PLA2);

    // ===== УЛИЦА (центр): контейнеры и укрытия, туннель на выходе =====
    B(-5, 10, 2.4f, 5.5f, 2.6f, M, CRED); B(5, 4, 5.5f, 2.4f, 2.6f, M, CBLU); B(0, 0, 2.4f, 2.4f, 1.0f, W, WOODd);
    WZ(14, -9, -3.5f, 0.3f, 1.1f, C, CON); WZ(13, 3.5f, 9, 0.3f, 1.9f, W, WOODd);   // низкая стенка и деревянный забор (простреливается)
    B(-7.5f, 1.5f, 1.5f, 1.5f, 1.4f, W, WOOD); B(8, -2.5f, 1.5f, 1.5f, 1.4f, W, WOODd);
    WX(-5, -12, -6, 0.6f, 3.4f, C, CON); WX(5, -12, -6, 0.6f, 3.4f, C, CON);       // туннель
    BY(-5.3f, 3.4f, -12, 5.3f, 3.8f, -6, C, CONd);
    B(-1.8f, -9, 0.8f, 0.8f, 3.4f, C, CON); B(1.8f, -9, 0.8f, 0.8f, 3.4f, C, CON);
    B(-7.65f, -9, 4.7f, 6, 4.f, P, PLA2); B(7.65f, -9, 4.7f, 6, 4.f, P, PLA);        // боковые блоки: проход на север только через туннель

    // ===== ЗАПАДНАЯ ЛИНИЯ =====
    B(-26, 8, 6, 2.4f, 2.6f, M, CBLU); B(-21, -2, 2.4f, 6, 2.6f, M, CRED);
    B(-20, 13, 2, 2, 1.4f, W, WOOD); BY(-20.5f, 1.4f, 12.5f, -19.5f, 2.4f, 13.5f, W, WOODd);
    WZ(2, -31, -26, 0.5f, 1.1f, C, CON); WZ(-5, -31, -24, 0.15f, 1.9f, W, WOODd);
    WX(-29.5f, 10, 16, 0.15f, 1.9f, W, WOODd); B(-24, 14, 3, 1.2f, 1.2f, W, WOOD);

    // ===== ВОСТОЧНАЯ ЛИНИЯ =====
    B(26, 6, 2.4f, 6, 2.6f, M, CGRN); B(22, -3, 6, 2.4f, 2.6f, M, CYEL);
    B(21, 12, 2, 2, 1.4f, W, WOODd); WZ(0, 24, 31, 0.15f, 1.9f, W, WOODd); B(27, 14, 1.2f, 3, 1.2f, W, WOOD);
    // Мостик над линией (проход под ним, на него — по ящикам)
    BY(13.5f, 2.7f, -7.5f, 21.5f, 3.0f, -4.5f, C, CON); B(14, -6, 1, 1, 2.7f, C, CON); B(21, -6, 1, 1, 2.7f, C, CON);
    B(15.5f, -2.8f, 1.6f, 1.6f, 1.0f, W, WOOD); BY(15.1f, 1.0f, -4.3f, 16.7f, 2.0f, -2.7f, W, WOODd);

    // ===== ПЛЕНТ A (запад): южная стена с проходом, чайный дом, платформа со ступенями =====
    WZ(-9, -31, -19, 0.6f, 3.5f, C, CON);  B(-16, -11, 2, 2, 1.4f, W, WOOD);
    WX(-12, -31, -26.5f, 0.8f, 3.8f, C, CON); WX(-12, -23.5f, -16, 0.8f, 3.8f, C, CON); WX(-12, -12.5f, -9, 0.8f, 3.8f, C, CON);
    // Дом: x[-31,-24], z[-27,-17]; двери: юг x[-29,-26], восток z[-22.5,-19.5]; окно на востоке z[-24,-22.5]
    WZ(-17, -31, -29, 0.5f, 4.f, P, PLA2); WZ(-17, -26, -24, 0.5f, 4.f, P, PLA2); LINT_Z(-17, -29, -26, 0.5f, PLA2);
    WX(-24, -27, -24, 0.5f, 4.f, P, PLA2); WIN_X(-24, -24, -22.5f, 0.5f, PLA2);
    WX(-24, -19.5f, -17, 0.5f, 4.f, P, PLA2); LINT_X(-24, -22.5f, -19.5f, 0.5f, PLA2);
    WZ(-27, -31, -24, 0.5f, 4.f, P, PLA2); ROOF(-31, -27.25f, -23.75f, -16.75f, PLA2);
    B(-28.5f, -22, 2, 2, 1.0f, W, WOOD); B(-26.2f, -25.5f, 1.2f, 1.2f, 1.2f, W, WOODd);
    B(-20, -18, 2, 2, 1.5f, W, WOOD); BY(-20.6f, 1.5f, -18.6f, -19.4f, 2.7f, -17.4f, W, WOODd);
    B(-24, -12, 3, 1.5f, 1.2f, M, MET); B(-27, -12, 0.9f, 0.9f, 1.0f, M, CRED); B(-27, -13.2f, 0.9f, 0.9f, 1.0f, M, CRED);
    BY(-21, 0.f, -30, -15, 1.6f, -25, P, PLA); addStairs(-21, -18.5f, -22, -1.f, 4, P, PLA);

    // ===== ПЛЕНТ B (восток): южная стена с проходом, склад, контейнерный двор =====
    WZ(-9, 17.5f, 31, 0.6f, 3.5f, C, CON);
    WX(12, -31, -26.5f, 0.8f, 3.8f, C, CON); WX(12, -23.5f, -16, 0.8f, 3.8f, C, CON); WX(12, -12.5f, -9, 0.8f, 3.8f, C, CON);
    // Склад: x[24,31], z[-29,-15]; двери: юг x[26,29], запад z[-24,-21]; окно на западе z[-26,-24.5]
    WZ(-15, 24, 26, 0.5f, 4.f, P, PLA); WZ(-15, 29, 31, 0.5f, 4.f, P, PLA); LINT_Z(-15, 26, 29, 0.5f, PLA);
    WX(24, -29, -26, 0.5f, 4.f, P, PLA); WIN_X(24, -26, -24.5f, 0.5f, PLA); WX(24, -24.5f, -24, 0.5f, 4.f, P, PLA);
    WX(24, -21, -15, 0.5f, 4.f, P, PLA); LINT_X(24, -24, -21, 0.5f, PLA);
    WZ(-29, 24, 31, 0.5f, 4.f, P, PLA); ROOF(23.75f, -29.25f, 31, -14.75f, PLA);
    B(27.5f, -23, 2.4f, 4, 2.6f, M, CGRN); B(29.5f, -17.5f, 1.4f, 1.4f, 1.2f, W, WOOD);
    B(19.5f, -21, 6, 2.4f, 2.6f, M, CGRN); B(18, -17.5f, 2, 2, 1.4f, W, WOOD); B(23, -9.8f, 1.6f, 1.6f, 1.1f, W, WOODd);
    B(15, -26, 2.4f, 4, 1.2f, M, MET);

    // ===== СЕВЕР: площадь push-зоны, двор защиты и ядро =====
    B(0, -15.5f, 3, 3, 1.1f, C, CON); B(-6.5f, -14.5f, 3, 1.2f, 0.9f, W, WOODd); B(6.5f, -14.5f, 3, 1.2f, 0.9f, W, WOODd);
    B(-4.5f, -18, 0.9f, 0.9f, 3.8f, C, CON); B(4.5f, -18, 0.9f, 0.9f, 3.8f, C, CON);
    WZ(-20, -12, -6.5f, 0.8f, 3.5f, C, CON); WZ(-20, 6.5f, 12, 0.8f, 3.5f, C, CON);
    B(-2.25f, -20, 1, 1, 4.f, C, CON); B(2.25f, -20, 1, 1, 4.f, C, CON);
    B(-9, -21.7f, 1.6f, 1.6f, 1.2f, W, WOOD); B(9, -21.7f, 1.6f, 1.6f, 1.2f, W, WOODd);   // укрытия у стены (не в проходах!)
    B(-3.6f, -24, 0.6f, 3.4f, 1.2f, C, CON); B(3.6f, -24, 0.6f, 3.4f, 1.2f, C, CON);       // барьеры у ядра
    B(-8.5f, -28.5f, 2, 1, 1.0f, W, WOODd); B(8.5f, -28.5f, 2, 1, 1.0f, W, WOODd);
    // Ядро (режим «Защита базы»; в остальных режимах — просто генератор)
    B(0, -26, 2, 2, 2.4f, M, MET);
    coreIdx_ = (int)boxes_.size() - 1;

    for (int i = 0; i < 5; ++i) {
        atkSpawn[i] = {-8.f + 4.f * i, 0.f, 27.f};
        defSpawn[i] = {-8.f + 4.f * i, 0.f, -30.f};
    }
    siteA = {{-22.f, 0.f, -14.f}, 5.f};
    siteB = {{ 22.f, 0.f, -14.f}, 5.f};
    pushZone = {{0.f, 0.f, -16.f}, 6.f};
    glm::vec3 d1[5] = {{-24, 0, -12}, {-17, 0, -19}, {24, 0, -12}, {17, 0, -19}, {-3, 0, -17}};
    glm::vec3 d2[5] = {{-8, 0, -22}, {-4, 0, -22.5f}, {0, 0, -23}, {4, 0, -22.5f}, {8, 0, -22}};
    glm::vec3 d3[5] = {{-5, 0, -27}, {5, 0, -27}, {-9, 0, -30}, {9, 0, -30}, {0, 0, -22}};
    glm::vec3 d4[3] = {{-4, 0, -17}, {0, 0, -18}, {4, 0, -17}};
    for (int i = 0; i < 5; ++i) { holdDefuse[i] = d1[i]; holdPush[i] = d2[i]; holdCore[i] = d3[i]; }
    for (int i = 0; i < 3; ++i) atkCore[i] = d4[i];
}

bool Level::overlapsAny(const AABB& a) const {
    for (const auto& b : boxes_) if (aabbOverlap(a, b.box)) return true;
    return false;
}

void Level::resolve(glm::vec3& pos, glm::vec3& vel, float r, float h, int axis, float delta, bool& ground) const {
    const float eps = 1e-4f;
    for (const auto& lb : boxes_) {
        if (!aabbOverlap(makeBody(pos, r, h), lb.box)) continue;
        if (axis == 0 || axis == 2) {
            // Авто-подъём на ступень/бордюр (как в CS): если верх бокса не выше kStepHeight и над ним свободно — встаём на него
            float rise = lb.box.max.y - pos.y;
            if (delta != 0.f && vel.y <= 0.1f && rise > 0.f && rise <= kStepHeight) {
                glm::vec3 up = pos; up.y = lb.box.max.y + eps;
                if (!overlapsAny(makeBody(up, r, h))) { pos = up; continue; }
            }
        }
        if (axis == 0) {
            if (delta > 0) pos.x = lb.box.min.x - r - eps; else if (delta < 0) pos.x = lb.box.max.x + r + eps; else continue;
            vel.x = 0.f;
        } else if (axis == 2) {
            if (delta > 0) pos.z = lb.box.min.z - r - eps; else if (delta < 0) pos.z = lb.box.max.z + r + eps; else continue;
            vel.z = 0.f;
        } else {
            if (delta > 0) { pos.y = lb.box.min.y - h - eps; vel.y = 0.f; }
            else if (delta < 0) { pos.y = lb.box.max.y; vel.y = 0.f; ground = true; }
        }
    }
}

bool Level::move(glm::vec3& pos, glm::vec3& vel, float r, float h, float dt) const {
    bool ground = false;
    float d = vel.x * dt; pos.x += d; resolve(pos, vel, r, h, 0, d, ground);
    d = vel.z * dt;       pos.z += d; resolve(pos, vel, r, h, 2, d, ground);
    d = vel.y * dt;       pos.y += d; resolve(pos, vel, r, h, 1, d, ground);
    if (pos.y < 0.f) { pos.y = 0.f; if (vel.y < 0.f) vel.y = 0.f; ground = true; }
    return ground;
}

bool Level::raycast(const glm::vec3& o, const glm::vec3& d, float maxDist, float& tOut) const {
    bool hit = false;
    float best = maxDist, t = 0.f;
    for (const auto& b : boxes_)
        if (rayAABB(o, d, b.box, t) && t < best) { best = t; hit = true; }
    if (d.y < -1e-6f) {
        t = -o.y / d.y;
        if (t > 0.f && t < best) { best = t; hit = true; }
    }
    tOut = best;
    return hit;
}

std::vector<RayBoxHit> Level::rayBoxes(const glm::vec3& o, const glm::vec3& d, float maxDist) const {
    std::vector<RayBoxHit> out;
    for (const auto& b : boxes_) {
        float tin, tout;
        if (rayAABBSpan(o, d, b.box, tin, tout) && tin < maxDist) out.push_back({tin, tout, &b});
    }
    std::sort(out.begin(), out.end(), [](const RayBoxHit& a, const RayBoxHit& c) { return a.tIn < c.tIn; });
    return out;
}

glm::vec3 Level::randomOpenPoint() const {
    for (int i = 0; i < 40; ++i) {
        float x = rng::range(-kHalfSize + 2.5f, kHalfSize - 2.5f), z = rng::range(-kHalfSize + 2.5f, kHalfSize - 2.5f);
        AABB probe{{x - 0.8f, 0.f, z - 0.8f}, {x + 0.8f, 3.f, z + 0.8f}};
        if (!overlapsAny(probe)) return {x, 0.f, z};
    }
    return {0.f, 0.f, -17.f};
}
