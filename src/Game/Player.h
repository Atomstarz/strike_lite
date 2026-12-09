#pragma once
// Игрок: обзор (каждый кадр), движение (фиксированный тик 64 Гц через модуль Movement), отдача, оружие.
#include <vector>
#include <glm/glm.hpp>
#include "Game/Weapon.h"
#include "Movement/MovementSystem.h"

class Input;
class Level;

class Player {
public:
    static constexpr float kUnits = 40.f;     // 40 юнитов CS = 1 метр (рост 72 u = 1,8 м)

    Player() = default;
    void reset(const glm::vec3& spawn);
    void setMovementConfig(const mv::MovementConfig& c) { move_ = mv::MovementSystem(c); }
    float tickDt() const { return move_.tickDt(); }

    void updateView(const Input& in, float dt, float sensDegPerPx, bool invertY);   // каждый кадр: мышь, отдача, оружие
    void tick(const mv::InputState& in, const Level& lv);                           // каждый тик симуляции

    void takeDamage(float d) { hp -= d; }
    void addPunch(const glm::vec2& pitchYawDeg);
    void switchTo(int idx);
    void setLoadout(const std::vector<WeaponDef>& defs);
    void resetLoadout();                 // только бесплатное оружие (пистолет, нож)
    void giveWeapon(int idx);            // купленное оружие заменяет прежнее в том же слоте
    void selectSlot(int slotType);       // 0 основное, 1 пистолет, 2 нож
    void nextOwned();

    bool alive() const { return hp > 0.f; }
    float height() const;                     // метры
    glm::vec3 eyePos() const;
    glm::vec3 aimDir() const;                 // с учётом отдачи
    float viewYaw() const { return yaw + punchYaw; }
    float viewPitch() const { return pitch + punchPitch; }
    float speed2d() const;                    // м/с
    float spreadDeg() const;                  // текущий разброс в градусах (зависит от скорости, приседа, оружия)
    float maxSpeedNow() const;                // u/s с учётом оружия, прицела, приседа, ходьбы

    Weapon& weapon() { return weapons[current]; }
    const Weapon& weapon() const { return weapons[current]; }

    glm::vec3 pos{0.f, 0.f, 0.f}, vel{0.f};   // метры (копия состояния модуля движения после тика)
    float yaw = 0.f, pitch = 0.f;             // радианы
    float punchPitch = 0.f, punchYaw = 0.f;   // «отдача камеры», возвращается к 0
    float hp = 100.f;
    bool onGround = true, crouching = false, quiet = false;   // quiet — зажат Shift (ходьба)
    float noise = 0.f;                        // радиус слышимости шагов (м)
    int current = 0;
    bool scoped = false, frozen = false, kit = false;         // scoped — смотрим в прицел
    float armor = 0.f;
    std::vector<bool> owned;
    std::vector<Weapon> weapons;
private:
    mv::WeaponSpeed weaponSpeed() const;
    mv::MovementSystem move_;
    mv::MoveState ms_;                        // единицы u; авторитетное состояние движения
    float crouchAmt_ = 0.f;
    int landNoiseTicks_ = 0;
    bool walkHeld_ = false;
};
