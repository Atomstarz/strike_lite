#pragma once
// Бот команды: видит и слышит врагов, выбирает цель, идёт к цели режима по навигационной сетке.
#include <vector>
#include <glm/glm.hpp>

class Level;
class Nav;

struct TargetInfo {          // потенциальная цель (противник)
    int id;                  // 0 — игрок
    glm::vec3 pos, eye;
    bool crouching;
    float noise;             // радиус шума цели
};

struct EnemyEvent {
    bool fired = false, hit = false;
    float damage = 0.f;
    glm::vec3 from{0.f}, to{0.f};
    int targetId = -1;
};

class Enemy {
public:
    enum class State { Idle, Patrol, Chase, Attack, Dead };

    Enemy(const glm::vec3& spawn, float skill, int team, int id);
    void respawn(const glm::vec3& p, float yawv);
    void setSkill(float s) { skill_ = s; }

    EnemyEvent update(float dt, const Level& lv, const Nav& nav, const std::vector<TargetInfo>& targets);
    bool takeDamage(float dmg, const glm::vec3& from);   // true, если убит
    bool rayHit(const glm::vec3& o, const glm::vec3& d, float maxT, float& tOut, bool& head) const;

    bool alive() const { return state != State::Dead; }
    glm::vec3 eyePos() const { return pos + glm::vec3(0.f, 1.6f, 0.f); }
    glm::vec3 forward() const;
    glm::vec3 gunPos() const;
    float noise() const;

    glm::vec3 pos, vel{0.f};
    float yaw, hp = 100.f;
    State state = State::Idle;
    float hitFlash = 0.f, deadTime = 0.f, flash = 0.f;

    int team, id;
    float armor = 0.f;
    int money = 800;
    bool rifle = false, kit = false;
    // Задаются из Game: цель-точка, удержание позиции (установка/разминирование), куда смотреть
    glm::vec3 goal{0.f};
    bool hasGoal = false, hold = false;
    float lookYaw = 0.f, actT = 0.f;

private:
    bool canSee(const Level& lv, const TargetInfo& t) const;
    void turn(float targetYaw, float rate, float dt);
    void moveToward(const glm::vec3& tgt, float speed, float dt, const Nav& nav, glm::vec2& want);

    float skill_;
    float fireTimer_ = 0.f, loseTimer_ = 0.f, strafeTimer_ = 0.f, stuck_ = 0.f, repathT_ = 0.f, noiseT_ = 0.f, speedNow_ = 0.f, idleT_ = 0.f;
    int burstLeft_ = 0, strafeDir_ = 0, pathIdx_ = 0;
    bool haveLast_ = false;
    float sideSign_ = 1.f;
    glm::vec3 lastKnown_{0.f}, pathGoal_{0.f};
    std::vector<glm::vec3> path_;
};
