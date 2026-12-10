// Карта «Bastion» (64x64): каменная крепость (запад, точка A), длинный центральный зал и
// промзона (центр/восток), реакторный зал с силосами и стальным мостиком (восток, точка B).
// Атака — юг (z > 0), защита — север (z < 0). Сайты, push-зона и ядро в тех же местах, что и на первой карте,
// поэтому режимы и логика ботов работают без изменений.
#include <initializer_list>
#include <vector>
#include "Game/Level.h"

void Level::buildBastion() {
    // Палитра: камень, песчаник, кирпич, дерево, сталь, ржавчина
    const glm::vec3 STN(124, 120, 112), STNd(96, 92, 88), STNl(150, 144, 132),
        SND(188, 168, 130), SNDd(160, 138, 104), WOOD(162, 118, 70), WOODd(124, 90, 56),
        MET(88, 102, 116), RUST(146, 84, 54), CBLU(62, 96, 146), CGRN(68, 118, 88), CYEL(192, 152, 54),
        CON(98, 106, 120), CONd(78, 86, 100);
    const float H = kHalfSize;
    const Mat C = Mat::Concrete, P = Mat::Plaster, W = Mat::Wood, M = Mat::Metal;

    auto B  = [&](float cx, float cz, float sx, float sz, float h, Mat m, glm::vec3 c) { addBox(cx, cz, sx, sz, h, m, c); };
    auto BY = [&](float x0, float y0, float z0, float x1, float y1, float z1, Mat m, glm::vec3 c) { addBoxY(x0, y0, z0, x1, y1, z1, m, c); };
    auto WZ = [&](float z, float x0, float x1, float th, float h, Mat m, glm::vec3 c) { addBoxY(x0, 0.f, z - th / 2, x1, h, z + th / 2, m, c); };  // стена вдоль X
    auto WX = [&](float x, float z0, float z1, float th, float h, Mat m, glm::vec3 c) { addBoxY(x - th / 2, 0.f, z0, x + th / 2, h, z1, m, c); };  // стена вдоль Z
    // Стена вдоль X с проёмами (gaps: пары x0,x1 по возрастанию); над каждым проёмом — перемычка от lintelY
    auto GAPSZ = [&](float z, float x0, float x1, std::initializer_list<float> gaps, float th, float h, Mat m, glm::vec3 c, float lintelY) {
        std::vector<float> g(gaps); float cur = x0;
        for (size_t i = 0; i + 1 < g.size(); i += 2) {
            if (g[i] > cur) WZ(z, cur, g[i], th, h, m, c);
            BY(g[i], lintelY, z - th / 2, g[i + 1], h, z + th / 2, m, c);
            cur = g[i + 1];
        }
        if (x1 > cur) WZ(z, cur, x1, th, h, m, c);
    };
    // То же для стены вдоль Z (gaps — пары z0,z1 по возрастанию)
    auto GAPSX = [&](float x, float z0, float z1, std::initializer_list<float> gaps, float th, float h, Mat m, glm::vec3 c, float lintelY) {
        std::vector<float> g(gaps); float cur = z0;
        for (size_t i = 0; i + 1 < g.size(); i += 2) {
            if (g[i] > cur) WX(x, cur, g[i], th, h, m, c);
            BY(x - th / 2, lintelY, g[i], x + th / 2, h, g[i + 1], m, c);
            cur = g[i + 1];
        }
        if (z1 > cur) WX(x, cur, z1, th, h, m, c);
    };
    auto WIN_X = [&](float x, float z0, float z1, float th, glm::vec3 c) {   // окно в стене вдоль Z: низ до 1.0 м, верх от 2.4 м
        BY(x - th / 2, 0.f, z0, x + th / 2, 1.0f, z1, P, c); BY(x - th / 2, 2.4f, z0, x + th / 2, 4.f, z1, P, c); };
    auto ROOF = [&](float x0, float z0, float x1, float z1, glm::vec3 c) { BY(x0, 3.6f, z0, x1, 4.0f, z1, P, c); };

    // ===== Внешние стены =====
    WZ(-H - 0.5f, -H - 1, H + 1, 1, 5.f, C, CONd);  WZ(H + 0.5f, -H - 1, H + 1, 1, 5.f, C, CONd);
    WX(-H - 0.5f, -H, H, 1, 5.f, C, CONd);          WX(H + 0.5f, -H, H, 1, 5.f, C, CONd);

    // ===== ЮГ: двор атаки, казармы по углам, фонтан, ворота в стене z=18 =====
    B(-27.5f, 27.5f, 9, 9, 4.5f, P, SNDd);  B(27.5f, 27.5f, 9, 9, 4.5f, P, SND);
    B(0, 25, 3.2f, 3.2f, 1.0f, C, STNl);    B(0, 25, 0.9f, 0.9f, 2.4f, C, STN);                 // фонтан
    B(-11, 22.5f, 2.4f, 1.2f, 1.2f, W, WOOD); B(11, 22.5f, 2.4f, 1.2f, 1.2f, W, WOODd);
    B(-17, 29, 1.6f, 1.6f, 1.4f, W, WOOD);    B(17, 29, 1.6f, 1.6f, 1.4f, W, WOODd);
    GAPSZ(18, -32, 32, {-26, -20, -3.5f, 3.5f, 20, 26}, 1.0f, 4.f, C, STN, 3.2f);              // западные, центральные и восточные ворота
    B(-4.5f, 18, 2, 2, 5.2f, C, STNd); B(4.5f, 18, 2, 2, 5.2f, C, STNd);                        // башни главных ворот

    // ===== ЦЕНТРАЛЬНЫЙ ЗАЛ x[-6.5, 6.5], z[-8, 18]: двери на обе стороны, ящики =====
    GAPSX(-6.5f, -8, 18, {-2, 1, 11, 14}, 0.6f, 4.f, P, SND, 2.6f);
    GAPSX( 6.5f, -8, 18, {-5, -2, 6, 9}, 0.6f, 4.f, P, SNDd, 2.6f);
    B(-3.5f, 13, 2.4f, 1.2f, 1.2f, W, WOOD);  B(3.2f, 8, 1.2f, 2.4f, 1.2f, W, WOODd);
    B(-3.5f, 3, 1.6f, 1.6f, 1.4f, W, WOOD);   B(2.5f, -0.5f, 1.4f, 1.4f, 1.0f, W, WOODd);
    B(0.f, 6, 1.5f, 1.5f, 1.4f, M, MET);
    B(-3, -6, 1, 1, 3.8f, C, STN); B(3, -6, 1, 1, 3.8f, C, STN);                                // колонны на выходе в площадь

    // ===== ЗАПАДНАЯ ЛИНИЯ: нижний двор -> верхнее поле -> крепость (A) =====
    GAPSZ(8.5f, -32, -6.5f, {-28, -21, -14, -8}, 0.8f, 3.5f, C, STN, 2.8f);                     // стена с двумя проходами
    B(-29.5f, 13, 2.4f, 5, 2.6f, M, RUST); B(-16, 14, 1.6f, 1.6f, 1.4f, W, WOOD); B(-23, 13, 3, 1.2f, 1.2f, W, WOODd);
    WX(-20.5f, -3.5f, 3.5f, 0.8f, 3.2f, C, STN); WZ(3.5f, -26, -20.5f, 0.6f, 1.1f, C, STNl);   // руина-«гэшка»
    B(-28, 0, 2.4f, 2.4f, 1.2f, W, WOOD); B(-28, 2.8f, 1.6f, 1.6f, 1.4f, W, WOODd);
    B(-12.5f, -4, 2, 2, 1.4f, W, WOOD);   B(-12, 3, 2.4f, 2.4f, 1.0f, C, STNl);                 // колодец

    // ===== ТОЧКА A — крепость x[-32,-12], z[-32,-8] =====
    GAPSZ(-8, -32, -12, {-27, -21, -17, -14}, 0.8f, 3.8f, C, STN, 2.8f);                        // Большие ворота (6 м) и потерна (3 м)
    GAPSX(-12, -32, -8, {-26.5f, -23.5f, -16, -12.5f}, 0.8f, 3.8f, C, STN, 2.8f);              // двери к площади
    // Донжон (северо-запад): вход с юга и с востока, окно на восток
    GAPSZ(-22, -32, -25, {-30, -27}, 0.6f, 4.f, P, SNDd, 2.6f);
    WX(-25, -32, -28, 0.6f, 4.f, P, SNDd); BY(-25.3f, 2.6f, -28, -24.7f, 4.f, -25, P, SNDd);
    WIN_X(-25, -25, -23.5f, 0.6f, SNDd); WX(-25, -23.5f, -22, 0.6f, 4.f, P, SNDd);
    ROOF(-32, -32, -24.75f, -21.75f, SNDd);
    B(-29.5f, -26.5f, 2, 2, 1.0f, W, WOOD); B(-27, -30, 1.2f, 1.2f, 1.2f, W, WOODd);
    // Бастион (платформа 2.4 м) со ступенями с юга и бруствером
    BY(-22, 0.f, -32, -14, 2.4f, -26, C, STNl);
    addStairs(-21, -18.5f, -21.5f, -1.f, 6, C, STNl);
    BY(-22, 2.4f, -26.3f, -21, 3.1f, -26, C, STN); BY(-18.5f, 2.4f, -26.3f, -14, 3.1f, -26, C, STN);
    // Укрытия на сайте
    B(-24.5f, -17, 2, 2, 1.4f, W, WOOD); B(-19, -12.5f, 2.4f, 1.2f, 1.2f, W, WOODd); B(-21.5f, -19.5f, 1.6f, 1.6f, 1.0f, W, WOOD);
    B(-30.5f, -13, 2.4f, 5, 2.6f, M, CBLU); B(-25.5f, -10.5f, 1.4f, 1.4f, 1.2f, W, WOODd);

    // ===== ВОСТОЧНАЯ ЛИНИЯ: двор грузовиков, ангар, переулок =====
    B(12, 13, 2, 2, 1.4f, W, WOOD);  B(16.5f, 11, 3, 1.2f, 1.2f, W, WOODd);  B(23, 12.5f, 2.4f, 2.4f, 1.2f, W, WOOD);
    B(29.5f, 12, 2.6f, 7, 2.8f, M, RUST);                                                       // прицеп
    // Ангар x[10.5,21], z[-6,6]: проёмы на юг, север, запад, восток; стеллажи внутри
    GAPSZ(6, 10.5f, 21, {13, 18}, 0.6f, 4.5f, P, SND, 3.0f);
    GAPSZ(-6, 10.5f, 21, {12, 17}, 0.6f, 4.5f, P, SND, 3.0f);
    GAPSX(10.5f, -6, 6, {0.5f, 3.5f}, 0.6f, 4.5f, P, SND, 3.0f);
    GAPSX(21, -6, 6, {-1.5f, 1.5f}, 0.6f, 4.5f, P, SND, 3.0f);
    B(15.5f, 0, 6, 1.4f, 2.6f, M, MET); B(12.5f, -3.5f, 2, 2, 1.4f, W, WOOD); B(18.5f, 3.2f, 2, 2, 1.2f, W, WOODd);
    // Переулок вдоль восточной стены
    B(24.5f, 3, 2.4f, 6, 2.6f, M, CYEL); B(28.5f, -3, 2.4f, 6, 2.6f, M, CGRN); B(24.5f, -3.5f, 1.4f, 1.4f, 1.2f, W, WOOD);

    // ===== ТОЧКА B — реакторный зал x[12,32], z[-32,-8] =====
    GAPSZ(-8, 12, 32, {14, 17.5f, 24, 30}, 0.8f, 3.8f, C, CON, 2.8f);                           // служебная дверь и ворота для грузовиков
    GAPSX(12, -32, -8, {-26.5f, -23.5f, -16, -12.5f}, 0.8f, 3.8f, C, CON, 2.8f);                // двери к площади
    B(16.5f, -28, 4.6f, 4.6f, 5.0f, C, CONd); B(24.5f, -28, 4.6f, 4.6f, 5.0f, C, CON);          // силосы
    BY(28, 0.f, -22, 32, 2.8f, -14.75f, M, MET);                                                // стальной мостик (2.8 м)
    addStairs(28.5f, 31, -9.5f, -1.f, 7, M, MET);
    B(20.5f, -17.5f, 2.4f, 2.4f, 1.2f, M, CYEL); B(25.5f, -11.5f, 1.6f, 1.6f, 1.4f, W, WOOD);
    B(19, -12, 1.4f, 1.4f, 1.0f, W, WOODd);      B(22.5f, -20.5f, 3.0f, 1.2f, 1.1f, C, CON);

    // ===== СЕВЕР: площадь push-зоны, внутренние ворота, двор ядра =====
    B(0, -14.5f, 3.4f, 3.4f, 1.0f, C, STNl);                                                    // постамент в центре push-зоны
    B(-6.5f, -13.5f, 3, 1.2f, 0.9f, W, WOODd); B(6.5f, -13.5f, 3, 1.2f, 0.9f, W, WOODd);
    B(-8.5f, -16.5f, 0.9f, 0.9f, 3.8f, C, STN); B(8.5f, -16.5f, 0.9f, 0.9f, 3.8f, C, STN);
    GAPSZ(-20, -12, 12, {-6.5f, 6.5f}, 0.8f, 3.5f, C, STN, 3.0f);
    B(-2.25f, -20, 1, 1, 4.f, C, STN); B(2.25f, -20, 1, 1, 4.f, C, STN);
    B(-10.5f, -23.5f, 1.6f, 1.6f, 1.2f, W, WOOD); B(10.5f, -23.5f, 1.6f, 1.6f, 1.2f, W, WOODd);
    B(-3.6f, -24, 0.6f, 3.4f, 1.2f, C, STN); B(3.6f, -24, 0.6f, 3.4f, 1.2f, C, STN);            // барьеры у ядра
    B(-8.5f, -28.5f, 2, 1, 1.0f, W, WOODd); B(8.5f, -28.5f, 2, 1, 1.0f, W, WOODd);
    // Ядро (режим «Защита базы»; в остальных режимах — просто генератор). Должно быть добавлено последним.
    B(0, -26, 2, 2, 2.4f, M, MET);
    coreIdx_ = (int)boxes_.size() - 1;

    for (int i = 0; i < 5; ++i) {
        atkSpawn[i] = {-8.f + 4.f * i, 0.f, 27.f};
        defSpawn[i] = {-8.f + 4.f * i, 0.f, -30.f};
    }
    siteA = {{-22.f, 0.f, -14.f}, 5.f};
    siteB = {{ 22.f, 0.f, -14.f}, 5.f};
    pushZone = {{0.f, 0.f, -16.f}, 6.f};
    glm::vec3 d1[5] = {{-26, 0, -12}, {-16, 0, -18}, {26.5f, 0, -15}, {17, 0, -17}, {-3, 0, -17}};
    glm::vec3 d2[5] = {{-8, 0, -22.5f}, {-5.5f, 0, -22.5f}, {0, 0, -22}, {5.5f, 0, -22.5f}, {8, 0, -22.5f}};
    glm::vec3 d3[5] = {{-5, 0, -27}, {5, 0, -27}, {-9, 0, -30}, {9, 0, -30}, {0, 0, -22}};
    glm::vec3 d4[3] = {{-4, 0, -17}, {0, 0, -18}, {4, 0, -17}};
    for (int i = 0; i < 5; ++i) { holdDefuse[i] = d1[i]; holdPush[i] = d2[i]; holdCore[i] = d3[i]; }
    for (int i = 0; i < 3; ++i) atkCore[i] = d4[i];
}
