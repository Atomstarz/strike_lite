#include "Game/Enemy.h"
#include <algorithm>
#include <cmath>
#include "Game/Level.h"
#include "Game/Nav.h"
#include "Math/Rng.h"

namespace {
constexpr float kR = 0.35f, kH = 1.8f;
float yawTo(const glm::vec3& d) { return std::atan2(d.x, -d.z); }
}

Enemy::Enemy(const glm::vec3& spawn, float skill, int team_, int id_)
    : pos(spawn), yaw(0.f), team(team_), id(id_), skill_(skill) {}

void Enemy::respawn(const glm::vec3& p, float yawv) {
    pos = p; vel = glm::vec3(0.f); yaw = yawv; lookYaw = yawv;
    hp = 100.f; state = State::Idle;
    hitFlash = deadTime = flash = 0.f;
    haveLast_ = false; loseTimer_ = 0.f; path_.clear(); pathIdx_ = 0; stuck_ = 0.f;
    hold = false; hasGoal = false; actT = 0.f; burstLeft_ = 0;
    repathT_ = 0.15f + 1.05f * (float)((id * 37) % 11) / 10.f;   // боты пересчитывают путь в разные тики (нет пиков нагрузки)
}

glm::vec3 Enemy::forward() const { return {std::sin(yaw), 0.f, -std::cos(yaw)}; }
glm::vec3 Enemy::gunPos() const {
    glm::vec3 right(std::cos(yaw), 0.f, std::sin(yaw));
    return pos + glm::vec3(0.f, 1.2f, 0.f) + forward() * 0.6f + right * 0.2f;
}
float Enemy::noise() const { return noiseT_ > 0.f ? 30.f : (speedNow_ > 3.f ? 8.f : 0.f); }

void Enemy::turn(float targetYaw, float rate, float dt) {
    float diff = wrapAngle(targetYaw - yaw);
    yaw += std::clamp(diff, -rate * dt, rate * dt);
}

// Поле зрения 120°, дальность 45 м, прямая видимость по лучу
bool Enemy::canSee(const Level& lv, const TargetInfo& t) const {
    glm::vec3 e = eyePos(), d = t.eye - e;
    float dist = glm::length(d);
    if (dist < 0.01f) return true;
    if (dist > 35.f) return false;
    glm::vec3 dn = d / dist;
    glm::vec2 d2(dn.x, dn.z);
    float l2 = glm::length(d2);
    if (dist > 5.f && l2 > 0.001f) {
        glm::vec3 f = forward();
        if (glm::dot(glm::vec2(f.x, f.z), d2 / l2) < 0.5f) return false;
    }
    float tt;
    return !lv.raycast(e, dn, dist - 0.2f, tt);
}

// Движение к точке по пути навигационной сетки
void Enemy::moveToward(const glm::vec3& tgt, float speed, float dt, const Nav& nav, glm::vec2& want) {
    repathT_ -= dt;
    if (repathT_ <= 0.f || glm::distance(pathGoal_, tgt) > 2.f) {
        path_ = nav.findPath(pos, tgt);
        pathIdx_ = 0; pathGoal_ = tgt; repathT_ = 1.2f;
    }
    glm::vec3 wp = tgt;
    if (pathIdx_ < (int)path_.size()) {
        glm::vec3 d = path_[pathIdx_] - pos; d.y = 0.f;
        if (glm::length(d) < 0.8f) ++pathIdx_;
        if (pathIdx_ < (int)path_.size()) wp = path_[pathIdx_];
    }
    glm::vec3 d = wp - pos; d.y = 0.f;
    float dd = glm::length(d);
    glm::vec3 dn = dd > 0.001f ? d / dd : forward();
    want = glm::vec2(dn.x, dn.z) * speed;
    if (stuck_ > 0.25f) {                              // упёрся — обходим сбоку
        want = glm::vec2(-dn.z, dn.x) * sideSign_ * speed;
        if (stuck_ > 1.2f) { sideSign_ = -sideSign_; stuck_ = 0.3f; repathT_ = 0.f; }
    }
    turn(yawTo(dn), 6.f, dt);
}

EnemyEvent Enemy::update(float dt, const Level& lv, const Nav& nav, const std::vector<TargetInfo>& targets) {
    EnemyEvent ev;
    if (state == State::Dead) { deadTime += dt; return ev; }
    hitFlash = std::max(0.f, hitFlash - dt);
    flash = std::max(0.f, flash - dt);
    noiseT_ = std::max(0.f, noiseT_ - dt);

    // --- Выбор цели: ближайший видимый противник, иначе услышанный ---
    const TargetInfo* seen = nullptr; float seenD = 1e9f;
    const TargetInfo* heard = nullptr; float heardD = 1e9f;
    for (const auto& t : targets) {
        float d = glm::distance(t.pos, pos);
        if (canSee(lv, t)) { if (d < seenD) { seenD = d; seen = &t; } }
        else if (d < t.noise && d < heardD) { heardD = d; heard = &t; }
    }
    if (seen) { lastKnown_ = seen->pos; haveLast_ = true; loseTimer_ = 0.f; }
    else if (heard) { lastKnown_ = heard->pos; haveLast_ = true; loseTimer_ = 0.f; }
    else { loseTimer_ += dt; if (loseTimer_ > 6.f) haveLast_ = false; }

    glm::vec2 want(0.f);
    State prev = state;
    if (seen && seenD <= 17.f) state = State::Attack;     // боты сближаются, а не стреляют с предела видимости
    else if (seen || haveLast_) state = State::Chase;
    else if (hasGoal && !hold && glm::distance(glm::vec3(goal.x, 0.f, goal.z), glm::vec3(pos.x, 0.f, pos.z)) > 1.5f) state = State::Patrol;
    else state = State::Idle;

    switch (state) {
    case State::Attack: {
        if (prev != State::Attack) { fireTimer_ = rng::range(0.3f, 0.6f) / skill_; burstLeft_ = 0; }
        glm::vec3 toT = seen->pos - pos; toT.y = 0.f;
        float dist = glm::length(toT);
        glm::vec3 dirT = dist > 0.001f ? toT / dist : forward();
        turn(yawTo(dirT), 7.f, dt);
        strafeTimer_ -= dt;
        if (strafeTimer_ <= 0.f) { strafeDir_ = rng::rangeInt(-1, 1); strafeTimer_ = rng::range(0.6f, 1.5f); }
        if (!hold) want = glm::vec2(-dirT.z, dirT.x) * (float)strafeDir_ * 1.8f;
        fireTimer_ -= dt;
        bool aimed = std::fabs(wrapAngle(yawTo(dirT) - yaw)) < 0.15f;
        if (aimed && fireTimer_ <= 0.f) {
            if (burstLeft_ <= 0) burstLeft_ = rng::rangeInt(2, 4);
            --burstLeft_;
            fireTimer_ = burstLeft_ > 0 ? (rifle ? 0.11f : 0.2f) : rng::range(0.7f, 1.3f) / skill_;
            ev.fired = true; ev.targetId = seen->id; ev.from = gunPos();
            flash = 0.06f; noiseT_ = 0.4f;
            float chance = (0.7f - dist * 0.025f) * skill_ * (seen->crouching ? 0.8f : 1.f);
            chance = std::clamp(chance, 0.08f, 0.85f);
            ev.hit = rng::range(0.f, 1.f) < chance;
            ev.damage = rifle ? 9.f + rng::range(0.f, 3.f) : 5.f + rng::range(0.f, 2.f);
            ev.to = ev.hit ? seen->pos + glm::vec3(0.f, 1.0f, 0.f)
                           : seen->pos + glm::vec3(rng::range(-1.2f, 1.2f), rng::range(0.2f, 1.6f), rng::range(-1.2f, 1.2f));
        }
        break;
    }
    case State::Chase: {
        glm::vec3 tgt = lastKnown_;
        if (glm::distance(glm::vec3(tgt.x, 0.f, tgt.z), glm::vec3(pos.x, 0.f, pos.z)) < 1.5f && !seen) { haveLast_ = false; break; }
        if (!hold) moveToward(tgt, 4.2f, dt, nav, want);
        break;
    }
    case State::Patrol:
        moveToward(goal, 3.8f, dt, nav, want);
        break;
    case State::Idle:
        idleT_ += dt;                                   // на позиции: медленно «осматриваемся»
        turn(lookYaw + 0.5f * std::sin(idleT_ * 0.7f + (float)id), 2.f, dt);
        break;
    case State::Dead: break;
    }

    // --- Физика (та же коллизия, что у игрока) ---
    glm::vec3 before = pos;
    vel.x = want.x; vel.z = want.y;
    vel.y -= 20.f * dt;
    lv.move(pos, vel, kR, kH, dt);
    float wl = glm::length(want);
    speedNow_ = wl;
    if (wl > 0.1f) {
        float moved = std::sqrt((pos.x - before.x) * (pos.x - before.x) + (pos.z - before.z) * (pos.z - before.z));
        if (moved < wl * dt * 0.3f) stuck_ += dt; else stuck_ = std::max(0.f, stuck_ - dt);
    } else stuck_ = 0.f;
    return ev;
}

bool Enemy::takeDamage(float dmg, const glm::vec3& from) {
    if (state == State::Dead) return false;
    hp -= dmg;
    hitFlash = 0.12f;
    if (hp <= 0.f) { state = State::Dead; deadTime = 0.f; return true; }
    lastKnown_ = from; haveLast_ = true; loseTimer_ = 0.f;   // откуда стреляют — туда и реагируем
    return false;
}

bool Enemy::rayHit(const glm::vec3& o, const glm::vec3& d, float maxT, float& tOut, bool& head) const {
    if (state == State::Dead) return false;
    AABB body{{pos.x - 0.35f, pos.y, pos.z - 0.35f}, {pos.x + 0.35f, pos.y + 1.45f, pos.z + 0.35f}};
    AABB hd{{pos.x - 0.2f, pos.y + 1.45f, pos.z - 0.2f}, {pos.x + 0.2f, pos.y + 1.85f, pos.z + 0.2f}};
    float tb = 0.f, th = 0.f;
    bool hb = rayAABB(o, d, body, tb) && tb < maxT;
    bool hh = rayAABB(o, d, hd, th) && th < maxT;
    if (!hb && !hh) return false;
    if (hh && (!hb || th <= tb + 0.02f)) { tOut = th; head = true; }
    else { tOut = tb; head = false; }
    return true;
}
