#include "Movement/MovementSystem.h"
#include <algorithm>
#include <cmath>

namespace mv {
namespace {

// Секунды -> тики (округление к ближайшему; детерминировано).
int Ticks(float seconds, float dt) { return (int)std::lround(seconds / dt); }

void ScaleHorizontal(Vec3& v, float s) { v.x *= s; v.z *= s; }

// Ограничить горизонтальную скорость сверху.
void CapHorizontal(Vec3& v, float cap) {
    float s = speed2D(v);
    if (s > cap && s > 1e-6f) ScaleHorizontal(v, cap / s);
}

// Трение (Source Friction): тормозим пропорционально скорости, но не слабее stopspeed.
void ApplyFriction(Vec3& v, const MovementConfig& c, float dt) {
    float speed = speed2D(v);
    if (speed < 0.1f) { v.x = v.z = 0.f; return; }
    float control = std::max(speed, c.stopSpeed);
    float drop = control * c.friction * dt;
    float newSpeed = std::max(speed - drop, 0.f);
    ScaleHorizontal(v, newSpeed / speed);
}

// Ускорение по земле (Source Accelerate): добавляем скорость вдоль wishdir, но не выше wishspeed.
// Шаг считается от max(floor, wishspeed) — так в CS:GO, чтобы присед и ходьба разгонялись быстро.
void Accelerate(Vec3& v, const Vec3& wishDir, float wishSpeed, float accel, float floorSpeed, float dt) {
    float current = v.x * wishDir.x + v.z * wishDir.z;
    float add = wishSpeed - current;
    if (add <= 0.f) return;
    float acc = std::min(accel * dt * std::max(floorSpeed, wishSpeed), add);
    v.x += wishDir.x * acc;
    v.z += wishDir.z * acc;
}

// Воздушное ускорение (Source AirAccelerate): цель ограничена airWishSpeedCap (30 u/s),
// но шаг считается от полного wishspeed — отсюда air-strafe и набор скорости поворотом мыши.
void AirAccelerate(Vec3& v, const Vec3& wishDir, float wishSpeed, const MovementConfig& c, float dt) {
    float capped = std::min(wishSpeed, c.airWishSpeedCap);
    float current = v.x * wishDir.x + v.z * wishDir.z;
    float add = capped - current;
    if (add <= 0.f) return;
    float acc = std::min(c.airAccelerate * wishSpeed * dt, add);
    v.x += wishDir.x * acc;
    v.z += wishDir.z * acc;
}

} // namespace

float MovementSystem::GetMaxSpeed(const WeaponSpeed& w, bool aiming, bool ducking, bool walking) const {
    float base = (aiming && w.maxSpeedScoped > 0.f) ? w.maxSpeedScoped : w.maxSpeed;
    float mod = 1.f;
    if (ducking) mod = std::min(mod, cfg_.duckModifier);
    if (walking) mod = std::min(mod, cfg_.walkModifier);
    return std::min(base * mod, cfg_.svMaxSpeed);
}

float MovementSystem::MoveInaccuracy01(const MoveState& st, const WeaponSpeed& w, bool aiming) const {
    if (!st.onGround) return 1.f;
    float base = (aiming && w.maxSpeedScoped > 0.f) ? w.maxSpeedScoped : w.maxSpeed;
    float thr = cfg_.accuracyThreshold * base;
    float sp = speed2D(st.vel);
    if (sp <= thr) return 0.f;
    return std::clamp((sp - thr) / std::max(base - thr, 1e-3f), 0.f, 1.f);
}

bool MovementSystem::IsAccurate(const MoveState& st, const WeaponSpeed& w, bool aiming) const {
    return MoveInaccuracy01(st, w, aiming) <= 0.f;
}

MoveEvents MovementSystem::Tick(MoveState& st, const InputState& in, const WeaponSpeed& weapon, bool aiming,
                                IWorldCollision& world, float jumpSubtick) const {
    const float dt = tickDt();
    const MovementConfig& c = cfg_;
    const Hull stand{c.hullHalfWidth, c.standHeight};
    const Hull duck{c.hullHalfWidth, c.duckHeight};
    MoveEvents ev;
    ++st.tick;

    // ---------- 1. Приседание ----------
    if (st.onGround) {
        if (in.crouchHeld) st.ducked = true;                          // присесть можно всегда
        else if (st.ducked && world.IsFree(st.pos, stand)) st.ducked = false;   // встать — только если есть место
    } else {
        if (in.crouchHeld && !st.ducked) {                            // присед в воздухе: подтягиваем ноги
            Vec3 lifted = st.pos; lifted.y += c.crouchJumpLift;
            st.ducked = true;
            if (!st.airLift && world.IsFree(lifted, duck)) { st.pos = lifted; st.airLift = true; }
        } else if (!in.crouchHeld && st.ducked) {                     // встать в воздухе
            Vec3 lowered = st.pos;
            if (st.airLift) lowered.y -= c.crouchJumpLift;
            if (world.IsFree(lowered, stand)) { st.pos = lowered; st.ducked = false; st.airLift = false; }
        }
    }

    // ---------- 2. Счётчики ----------
    const bool wasGround = st.onGround;
    if (wasGround) { ++st.groundTicks; st.airTicks = 0; if (st.landPending) ++st.landTicks; }
    else { st.groundTicks = 0; ++st.airTicks; }
    if (st.jumpCooldown > 0) --st.jumpCooldown;
    if (in.jumpPressed || in.jumpThrowPressed) st.jumpBuffer = std::max(1, Ticks(c.jumpBuffer, dt));
    const int windowTicks = Ticks(c.bhopWindow, dt);

    // ---------- 3. Желаемое движение ----------
    const float baseMax = (aiming && weapon.maxSpeedScoped > 0.f) ? weapon.maxSpeedScoped : weapon.maxSpeed;
    const float maxSpeed = GetMaxSpeed(weapon, aiming, st.ducked, in.walkHeld);
    const Vec3 fwd{std::sin(st.yaw), 0.f, -std::cos(st.yaw)}, right{std::cos(st.yaw), 0.f, std::sin(st.yaw)};
    Vec3 wish = fwd * ((in.forward ? 1.f : 0.f) - (in.back ? 1.f : 0.f)) + right * ((in.right ? 1.f : 0.f) - (in.left ? 1.f : 0.f));
    const bool anyInput = length(wish) > 1e-4f;
    const Vec3 wishDir = anyInput ? normalize(wish) : Vec3{};
    const float wishSpeed = anyInput ? maxSpeed : 0.f;    // диагональ не быстрее: направление нормализовано

    // ---------- 4. Прыжок ----------
    const bool wantJump = st.jumpBuffer > 0 || (c.autoBunnyhopping && in.jumpHeld);
    bool jumped = false;
    if (wasGround && st.jumpCooldown == 0 && wantJump) {
        const bool chained = st.landPending && st.landTicks <= windowTicks;
        st.bhopChain = chained ? st.bhopChain + 1 : 1;
        ev.bhopChained = chained;
        st.landPending = false;
        st.vel.y = c.jumpImpulse;
        // Потолок скорости: при включённом банихопе — bhopSpeedCap, иначе как в CS:GO (1.1 * maxSpeed).
        CapHorizontal(st.vel, c.enableBunnyhopping ? c.bhopSpeedCap : c.preventBhopFactor * baseMax);
        if (in.crouchHeld) {                                          // crouch-jump
            st.ducked = true;
            Vec3 lifted = st.pos; lifted.y += c.crouchJumpLift;
            if (world.IsFree(lifted, duck)) { st.pos = lifted; st.airLift = true; }
        }
        st.jumpCooldown = Ticks(c.jumpSpamPenalty, dt);
        st.jumpBuffer = 0;
        if (in.jumpThrowPressed) st.jumpThrowTicks = std::max(1, Ticks(c.jumpThrowDelay, dt));
        st.onGround = false;
        jumped = true;
        ev.jumped = true;
    }

    // ---------- 5. Земля / воздух ----------
    if (!jumped && wasGround) {
        if (st.landPending && st.landTicks > windowTicks) {           // окно банихопа пропущено — штраф
            CapHorizontal(st.vel, c.landPenaltyFraction * baseMax);
            st.landPending = false;
            st.bhopChain = 0;
            ev.bhopPenalty = true;
        }
        // В окне банихопа при намерении прыгнуть трение не применяется (скорость сохраняется).
        const bool bhopIntent = st.landPending && st.landTicks <= windowTicks && (in.jumpHeld || st.jumpBuffer > 0);
        if (!bhopIntent) ApplyFriction(st.vel, c, dt);
        Accelerate(st.vel, wishDir, wishSpeed, c.accelerate, c.accelWishSpeedFloor, dt);
        st.vel.y = -c.groundStickSpeed;                               // прижимаем к полу
    } else {
        st.vel.y -= c.gravity * dt * 0.5f;                            // StartGravity (половинный шаг; на тике прыжка тоже)
        AirAccelerate(st.vel, wishDir, wishSpeed, c, dt);
        if (c.enableBunnyhopping) CapHorizontal(st.vel, c.bhopSpeedCap);   // без банихопа потолок действует только в момент прыжка
    }

    // ---------- 6. Коллизии ----------
    const float preVy = st.vel.y;
    MoveResult r = world.MoveCharacter(st.pos, st.vel, dt, st.ducked ? duck : stand, kMoveNone);
    st.pos = r.pos;
    st.vel = r.vel;
    if (jumped && jumpSubtick >= 0.f)                                 // sub-tick: прыжок случился позже начала тика
        st.pos.y -= c.jumpImpulse * dt * std::clamp(jumpSubtick, 0.f, 1.f);

    // ---------- 7. Гравитация (вторая половина) и приземление ----------
    if (!r.onGround) st.vel.y -= c.gravity * dt * 0.5f;               // FinishGravity
    if (r.onGround) {
        if (!wasGround) {                                             // приземлились
            ev.landed = true;
            ev.fallSpeed = std::max(0.f, -preVy);
            st.landPending = true;
            st.landTicks = 0;
            st.airLift = false;
        }
        st.vel.y = 0.f;
    }
    st.onGround = r.onGround;

    // ---------- 8. Jump-throw ----------
    if (st.jumpThrowTicks > 0 && --st.jumpThrowTicks == 0) ev.releaseAttack = true;

    if (st.jumpBuffer > 0 && !jumped) --st.jumpBuffer;
    ev.speed2D = speed2D(st.vel);
    return ev;
}

} // namespace mv
