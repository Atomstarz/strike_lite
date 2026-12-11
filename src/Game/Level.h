#pragma once
// Уровень 64x64: стены/ящики (AABB), коллизии, лучи, зоны режимов и спавны.
#include <vector>
#include <glm/glm.hpp>
#include "Math/Geometry.h"

// Материал поверхности: влияет на вид (шейдер), на эффекты попаданий и на простреливание.
enum class Mat : unsigned char { Floor = 0, Concrete = 1, Wood = 2, Metal = 3, Plaster = 4 };

// Доля урона, сохраняющаяся после прохода через ~0.5 м материала (0 — не простреливается).
inline float matPenetration(Mat m) {
    switch (m) {
    case Mat::Wood: return 0.78f;
    case Mat::Plaster: return 0.55f;
    case Mat::Metal: return 0.35f;
    default: return 0.f;
    }
}

struct LevelBox {
    AABB box;
    glm::vec3 color;  // 0..255
    Mat mat = Mat::Concrete;
};

// Один объект на пути луча: вход/выход и сам бокс (для простреливания).
struct RayBoxHit {
    float tIn, tOut;
    const LevelBox* box;
};

struct Zone {
    glm::vec3 pos;
    float radius;
};

class Level {
public:
    static constexpr float kHalfSize = 32.f;
    static constexpr float kStepHeight = 0.45f;   // авто-подъём на ступени до 18 u (как в CS)

    static constexpr int kMapCount = 3;
    static const char* mapName(int id) { return id == 1 ? "Bastion" : (id == 2 ? "Equinox" : "Old Town"); }
    explicit Level(int mapId = 0);   // 0 — Old Town (первая карта), 1 — Bastion, 2 — Equinox (симметричная)
    const std::vector<LevelBox>& boxes() const { return boxes_; }
    AABB coreBox() const { return boxes_[coreIdx_].box; }
    glm::vec3 coreCenter() const { return coreBox().center(); }
    bool isCore(const LevelBox* b) const { return b == &boxes_[coreIdx_]; }

    bool overlapsAny(const AABB& a) const;
    bool move(glm::vec3& pos, glm::vec3& vel, float radius, float height, float dt) const;
    bool raycast(const glm::vec3& o, const glm::vec3& d, float maxDist, float& tOut) const;
    // Все боксы на пути луча по порядку (для расчёта простреливания).
    std::vector<RayBoxHit> rayBoxes(const glm::vec3& o, const glm::vec3& d, float maxDist) const;
    glm::vec3 randomOpenPoint() const;

    // Точки интереса (атака — юг, защита — север)
    glm::vec3 atkSpawn[5], defSpawn[5];
    Zone siteA, siteB, pushZone;
    glm::vec3 holdDefuse[5];   // позиции защитников в режиме разминирования
    glm::vec3 holdPush[5];     // удержание зоны в режиме пуш
    glm::vec3 holdCore[5];     // защита ядра
    glm::vec3 atkCore[3];      // подходы атаки к ядру

private:
    void buildCity();      // Level.cpp: карта 0
    void buildBastion();   // Level_Bastion.cpp: карта 1
    void buildEquinox();   // Level_Equinox.cpp: карта 2
    void addBox(float cx, float cz, float sx, float sz, float h, Mat m, glm::vec3 color);
    void addBoxY(float x0, float y0, float z0, float x1, float y1, float z1, Mat m, glm::vec3 color);
    void addStairs(float x0, float x1, float zStart, float dirZ, int steps, Mat m, glm::vec3 color);
    void resolve(glm::vec3& pos, glm::vec3& vel, float r, float h, int axis, float delta, bool& ground) const;

    std::vector<LevelBox> boxes_;
    int coreIdx_ = 0;
};
