#pragma once
// Рендер 3D-сцены: уровень, боты, трассеры, модель оружия (из файла или встроенная заготовка).
#include <vector>
#include "Game/Enemy.h"
#include "Game/Level.h"
#include "Game/Player.h"
#include "Game/Tracer.h"

// Данные режима для отрисовки сцены
struct SceneInfo {
    float scopeAmt = 0.f;
    int playerTeam = 0;        // 0 атака, 1 защита
    int enemyColor = 0;        // палитра врагов
    int mode = 0;              // 0 разминирование, 1 пуш, 2 защита базы
    bool bombPlanted = false, bombDropped = false;
    glm::vec3 bombPos{0.f};
    float coreFrac = 1.f;      // здоровье ядра 0..1
};

class Renderer {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void setQuality(int q);               // 0 низкое, 1 среднее, 2 высокое (детализация, дальность фасок)
    long vertsLastFrame() const;          // вершин уровня на кадре (для метрик)
    void setFov(float f) { fov_ = f; }   // вертикальный FOV, градусы
    void loadWeapons(const std::vector<WeaponDef>& defs);   // грузит .glb/.obj из weapons.cfg
    void drawWorld(const Player& p, const Level& lv, const std::vector<Enemy>& enemies,
                   const std::vector<Tracer>& tracers, const std::vector<Particle>& particles, const SceneInfo& info) const;
    // Проекция точки мира на экран (false, если позади камеры)
    bool project(const Player& p, const glm::vec3& world, float& sx, float& sy) const;
private:
    void drawLevel(const Level& lv, const SceneInfo& info) const;
    void drawEnemySolid(const Enemy& e, const SceneInfo& info) const;     // тела (с освещением)
    void drawEnemyOverlay(const Enemy& e, const SceneInfo& info) const;   // контуры и тени
    void drawViewmodel(const Player& p, float wallDist, float scopeAmt) const;

    void setMaterial(int id) const;        // id материала для шейдера (15 — без узора)
    struct Impl;
    Impl* impl_;
    float fov_ = 75.f;
};
