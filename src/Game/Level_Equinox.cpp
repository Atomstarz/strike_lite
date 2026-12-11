// Карта «Equinox» (64x64) — полностью симметричная относительно оси x = 0.
// Левая половина (точка A) строится вручную, правая (точка B) получается зеркальным отражением КАЖДОГО объекта
// (mirror() ниже), поэтому стороны A и B равны по построению: те же пути, укрытия и углы обзора.
// Тёплая палитра слева (песчаник), холодная справа (стены меняют каналы R и B) — только для ориентации, на геймплей не влияет.
// Атака — юг (z > 0), защита — север (z < 0). Сайты, push-зона и ядро — на тех же местах, что на остальных картах.
#include <initializer_list>
#include <vector>
#include "Game/Level.h"

void Level::buildEquinox() {
    const glm::vec3 STN(124, 120, 112), STNd(96, 92, 88), STNl(150, 144, 132),
        SND(188, 168, 130), SNDd(160, 138, 104), WOOD(162, 118, 70), WOODd(124, 90, 56),
        MET(88, 102, 116), RUST(146, 84, 54), CBLU(62, 96, 146), CON(98, 106, 120), CONd(78, 86, 100);
    const float H = kHalfSize;
    const Mat C = Mat::Concrete, P = Mat::Plaster, W = Mat::Wood, M = Mat::Metal;

    auto B  = [&](float cx, float cz, float sx, float sz, float h, Mat m, glm::vec3 c) { addBox(cx, cz, sx, sz, h, m, c); };
    auto BY = [&](float x0, float y0, float z0, float x1, float y1, float z1, Mat m, glm::vec3 c) { addBoxY(x0, y0, z0, x1, y1, z1, m, c); };
    auto WZ = [&](float z, float x0, float x1, float th, float h, Mat m, glm::vec3 c) { addBoxY(x0, 0.f, z - th / 2, x1, h, z + th / 2, m, c); };
    auto WX = [&](float x, float z0, float z1, float th, float h, Mat m, glm::vec3 c) { addBoxY(x - th / 2, 0.f, z0, x + th / 2, h, z1, m, c); };
    auto GAPSZ = [&](float z, float x0, float x1, std::initializer_list<float> gaps, float th, float h, Mat m, glm::vec3 c, float lintelY) {
        std::vector<float> g(gaps); float cur = x0;
        for (size_t i = 0; i + 1 < g.size(); i += 2) {
            if (g[i] > cur) WZ(z, cur, g[i], th, h, m, c);
            BY(g[i], lintelY, z - th / 2, g[i + 1], h, z + th / 2, m, c);
            cur = g[i + 1];
        }
        if (x1 > cur) WZ(z, cur, x1, th, h, m, c);
    };
    auto GAPSX = [&](float x, float z0, float z1, std::initializer_list<float> gaps, float th, float h, Mat m, glm::vec3 c, float lintelY) {
        std::vector<float> g(gaps); float cur = z0;
        for (size_t i = 0; i + 1 < g.size(); i += 2) {
            if (g[i] > cur) WX(x, cur, g[i], th, h, m, c);
            BY(x - th / 2, lintelY, g[i], x + th / 2, h, g[i + 1], m, c);
            cur = g[i + 1];
        }
        if (z1 > cur) WX(x, cur, z1, th, h, m, c);
    };
    auto WIN_X = [&](float x, float z0, float z1, float th, glm::vec3 c) {
        BY(x - th / 2, 0.f, z0, x + th / 2, 1.0f, z1, P, c); BY(x - th / 2, 2.4f, z0, x + th / 2, 4.f, z1, P, c); };
    auto ROOF = [&](float x0, float z0, float x1, float z1, glm::vec3 c) { BY(x0, 3.6f, z0, x1, 4.0f, z1, P, c); };
    // Отразить все объекты, добавленные начиная с индекса from, относительно x = 0
    auto mirror = [&](size_t from) {
        const size_t n = boxes_.size();
        for (size_t i = from; i < n; ++i) {
            auto b = boxes_[i];
            glm::vec3 c = b.color;
            if (b.mat == Mat::Plaster || b.mat == Mat::Concrete) c = {c.z, c.y, c.x};   // холодная палитра
            addBoxY(-b.box.max.x, b.box.min.y, b.box.min.z, -b.box.min.x, b.box.max.y, b.box.max.z, b.mat, c);
        }
    };

    // ===== Внешние стены =====
    WZ(-H - 0.5f, -H - 1, H + 1, 1, 5.f, C, CONd);  WZ(H + 0.5f, -H - 1, H + 1, 1, 5.f, C, CONd);
    WX(-H - 0.5f, -H, H, 1, 5.f, C, CONd);          WX(H + 0.5f, -H, H, 1, 5.f, C, CONd);

    // ===== Центральные (самосимметричные) объекты =====
    GAPSZ(18, -32, 32, {-26, -20, -3.5f, 3.5f, 20, 26}, 1.0f, 4.f, C, STN, 3.2f);            // южная стена с тремя воротами
    B(-4.5f, 18, 2, 2, 5.2f, C, STNd); B(4.5f, 18, 2, 2, 5.2f, C, STNd);                      // башни главных ворот
    B(0, 25, 3.2f, 3.2f, 1.0f, C, STNl); B(0, 25, 0.9f, 0.9f, 2.4f, C, STN);                  // фонтан
    B(0, 6, 5, 5, 3.6f, P, SNDd);                                                              // центральный блок — делит середину на два коридора
    B(0, 13.5f, 2.4f, 1.2f, 1.2f, W, WOOD); B(0, -1.5f, 2.4f, 1.2f, 1.2f, W, WOOD);           // укрытия в центре
    B(0, -14.5f, 3.4f, 3.4f, 1.0f, C, STNl);                                                    // постамент push-зоны
    GAPSZ(-20, -12, 12, {-6.5f, 6.5f}, 0.8f, 3.5f, C, STN, 3.0f);                             // внутренние ворота
    B(-2.25f, -20, 1, 1, 4.f, C, STN); B(2.25f, -20, 1, 1, 4.f, C, STN);

    // ===== ЛЕВАЯ ПОЛОВИНА (x < 0) -> отражается вправо =====
    const size_t half = boxes_.size();

    // Юг: казарма, укрытия двора
    B(-27.5f, 27.5f, 9, 9, 4.5f, P, SNDd);
    B(-11, 22.5f, 2.4f, 1.2f, 1.2f, W, WOOD); B(-17, 29, 1.6f, 1.6f, 1.4f, W, WOODd);

    // Середина: стена коридора (x = -9) с двумя широкими проёмами, укрытия
    GAPSX(-9, -8, 18, {-3, 2, 10, 15}, 0.6f, 4.f, P, SND, 2.8f);
    B(-5, 11.5f, 1.6f, 1.6f, 1.4f, W, WOOD); B(-5.5f, -0.5f, 1.4f, 1.4f, 1.2f, W, WOODd);
    B(-4, -6, 1, 1, 3.8f, C, STN);                                                             // колонна на выходе в площадь

    // Боковая линия: стена с двумя проходами, нижний двор, верхнее поле
    GAPSZ(8.5f, -32, -9, {-28, -21, -16, -10.5f}, 0.8f, 3.5f, C, STN, 2.8f);
    B(-29.5f, 13, 2.4f, 5, 2.6f, M, RUST); B(-16, 14, 1.6f, 1.6f, 1.4f, W, WOOD); B(-23, 13, 3, 1.2f, 1.2f, W, WOODd);
    WX(-20.5f, -3.5f, 3.5f, 0.8f, 3.2f, C, STN); WZ(3.5f, -26, -20.5f, 0.6f, 1.1f, C, STNl);
    B(-28, 0, 2.4f, 2.4f, 1.2f, W, WOOD); B(-28, 2.8f, 1.6f, 1.6f, 1.4f, W, WOODd);
    B(-13.5f, -4, 2, 2, 1.4f, W, WOOD); B(-13, 3.5f, 2.4f, 2.4f, 1.0f, C, STNl);               // укрытие и колодец

    // Точка A: крепость x[-32,-12], z[-32,-8]
    GAPSZ(-8, -32, -12, {-27, -21, -17, -14}, 0.8f, 3.8f, C, STN, 2.8f);
    GAPSX(-12, -32, -8, {-26.5f, -23.5f, -16, -12.5f}, 0.8f, 3.8f, C, STN, 2.8f);
    GAPSZ(-22, -32, -25, {-30, -27}, 0.6f, 4.f, P, SNDd, 2.6f);                                // донжон
    WX(-25, -32, -28, 0.6f, 4.f, P, SNDd); BY(-25.3f, 2.6f, -28, -24.7f, 4.f, -25, P, SNDd);
    WIN_X(-25, -25, -23.5f, 0.6f, SNDd); WX(-25, -23.5f, -22, 0.6f, 4.f, P, SNDd);
    ROOF(-32, -32, -24.75f, -21.75f, SNDd);
    B(-29.5f, -26.5f, 2, 2, 1.0f, W, WOOD); B(-27, -30, 1.2f, 1.2f, 1.2f, W, WOODd);
    BY(-22, 0.f, -32, -14, 2.4f, -26, C, STNl);                                                // бастион 2.4 м со ступенями
    addStairs(-21, -18.5f, -21.5f, -1.f, 6, C, STNl);
    BY(-22, 2.4f, -26.3f, -21, 3.1f, -26, C, STN); BY(-18.5f, 2.4f, -26.3f, -14, 3.1f, -26, C, STN);
    B(-24.5f, -17, 2, 2, 1.4f, W, WOOD); B(-19, -12.5f, 2.4f, 1.2f, 1.2f, W, WOODd); B(-21.5f, -19.5f, 1.6f, 1.6f, 1.0f, W, WOOD);
    B(-30.5f, -13, 2.4f, 5, 2.6f, M, CBLU); B(-25.5f, -10.5f, 1.4f, 1.4f, 1.2f, W, WOODd);

    // Площадь и двор ядра (левая сторона)
    B(-6.5f, -13.5f, 3, 1.2f, 0.9f, W, WOODd); B(-8.5f, -16.5f, 0.9f, 0.9f, 3.8f, C, STN);
    B(-10.5f, -23.5f, 1.6f, 1.6f, 1.2f, W, WOOD); B(-3.6f, -24, 0.6f, 3.4f, 1.2f, C, STN);
    B(-8.5f, -28.5f, 2, 1, 1.0f, W, WOODd);

    mirror(half);

    // Ядро — последним (coreIdx_)
    B(0, -26, 2, 2, 2.4f, M, MET);
    coreIdx_ = (int)boxes_.size() - 1;

    for (int i = 0; i < 5; ++i) {
        atkSpawn[i] = {-8.f + 4.f * i, 0.f, 27.f};
        defSpawn[i] = {-8.f + 4.f * i, 0.f, -30.f};
    }
    siteA = {{-22.f, 0.f, -14.f}, 5.f};
    siteB = {{ 22.f, 0.f, -14.f}, 5.f};
    pushZone = {{0.f, 0.f, -16.f}, 6.f};
    glm::vec3 d1[5] = {{-26, 0, -12}, {-16, 0, -18}, {26, 0, -12}, {16, 0, -18}, {0, 0, -17}};
    glm::vec3 d2[5] = {{-8, 0, -22.5f}, {-5.5f, 0, -22.5f}, {0, 0, -22}, {5.5f, 0, -22.5f}, {8, 0, -22.5f}};
    glm::vec3 d3[5] = {{-5, 0, -27}, {5, 0, -27}, {-9, 0, -30}, {9, 0, -30}, {0, 0, -22}};
    glm::vec3 d4[3] = {{-4, 0, -17}, {0, 0, -18}, {4, 0, -17}};
    for (int i = 0; i < 5; ++i) { holdDefuse[i] = d1[i]; holdPush[i] = d2[i]; holdCore[i] = d3[i]; }
    for (int i = 0; i < 3; ++i) atkCore[i] = d4[i];
}
