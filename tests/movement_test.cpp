// Тест модуля движения без движка и рендера: плоский пол + опциональный ящик.
// Сценарии: разгон, высота прыжка и crouch-jump, банихоп-цепочка, пропущенное окно,
// контр-страйф, спам прыжка, детерминизм. Печатает измерения.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include "Movement/MovementSystem.h"
#include "Movement/WeaponSpeeds.h"

using namespace mv;

// Мир: пол y=0 + опциональная твёрдая платформа на x >= crateX0 (стена сбоку, пол сверху).
class TestWorld : public IWorldCollision {
public:
    float crateX0 = 0, crateTop = 0;     // crateTop > 0 — платформа есть
    MoveResult MoveCharacter(const Vec3& pos, const Vec3& vel, float dt, const Hull& hull, uint32_t) override {
        MoveResult r; r.pos = pos; r.vel = vel;
        r.pos.x += vel.x * dt; r.pos.z += vel.z * dt;
        const bool hasCrate = crateTop > 0.f;
        if (hasCrate && pos.y < crateTop - 0.01f && r.pos.x + hull.halfWidth > crateX0) {   // бок платформы: упираемся
            r.pos.x = crateX0 - hull.halfWidth; r.vel.x = 0.f; r.hitWall = true;
        }
        r.pos.y += vel.y * dt;
        float floorY = (hasCrate && r.pos.x + hull.halfWidth > crateX0 && pos.y >= crateTop - 0.01f) ? crateTop : 0.f;
        if (r.pos.y <= floorY && vel.y <= 0.f) { r.pos.y = floorY; r.vel.y = 0.f; r.onGround = true; }
        return r;
    }
    bool IsFree(const Vec3&, const Hull&) const override { return true; }
};

static const WeaponSpeed kAK = ToWeaponSpeed(*FindWeaponSpeed("ak47"));
static const WeaponSpeed kAWP = ToWeaponSpeed(*FindWeaponSpeed("awp"));

static MoveState grounded() { MoveState s; s.onGround = true; return s; }
static void settle(const MovementSystem& m, MoveState& s, TestWorld& w) { InputState in; for (int i = 0; i < 3; ++i) m.Tick(s, in, kAK, false, w); }

static void testAcceleration() {
    std::printf("\n== 1. Разгон/скорости (AK-47, maxSpeed 215) ==\n");
    MovementSystem m; TestWorld w;
    struct Case { const char* name; bool walk, duck; } cs[] = {{"бег", false, false}, {"ходьба Shift", true, false}, {"присед", false, true}};
    for (auto& c : cs) {
        MoveState s = grounded(); settle(m, s, w);
        InputState in; in.forward = true; in.walkHeld = c.walk; in.crouchHeld = c.duck;
        int t99 = -1;
        for (int i = 1; i <= 60; ++i) { m.Tick(s, in, kAK, false, w); if (t99 < 0 && speed2D(s.vel) >= 0.99f * m.GetMaxSpeed(kAK, false, c.duck, c.walk)) t99 = i; }
        std::printf("%-14s итог %.1f u/s (ожид. %.1f), 99%% за %d тиков (%.0f мс)\n", c.name, speed2D(s.vel),
                    m.GetMaxSpeed(kAK, false, c.duck, c.walk), t99, t99 * 1000.f / 64.f);
    }
    std::printf("AWP: бег %.0f, в прицеле %.0f, присед %.1f\n", m.GetMaxSpeed(kAWP, false, false, false),
                m.GetMaxSpeed(kAWP, true, false, false), m.GetMaxSpeed(kAWP, false, true, false));
}

static float jumpPeak(bool crouch) {
    MovementSystem m; TestWorld w; MoveState s = grounded(); settle(m, s, w);
    InputState in; in.jumpPressed = true; in.crouchHeld = crouch;
    float peak = 0.f;
    for (int i = 0; i < 100; ++i) { m.Tick(s, in, kAK, false, w); in.jumpPressed = false; peak = std::max(peak, s.pos.y); }
    return peak;
}

static void testJumpHeight() {
    std::printf("\n== 2. Высота прыжка ==\n");
    std::printf("обычный прыжок: пик %.1f u (ожид. ~57)\n", jumpPeak(false));
    std::printf("crouch-jump:    пик %.1f u (ожид. ~69)\n", jumpPeak(true));
    // Платформа высотой 64 u: стоим вплотную, прыгаем и держим вперёд.
    for (int cj = 0; cj < 2; ++cj) {
        MovementSystem m; TestWorld w; w.crateX0 = 0.f; w.crateTop = 64.f;
        MoveState s = grounded(); s.pos.x = -w.crateX0 - 15.f; s.yaw = 1.5707963f;   // смотрим вдоль +X
        settle(m, s, w);
        InputState in; in.forward = true; in.jumpPressed = true; in.crouchHeld = cj;
        bool onTop = false;
        for (int i = 0; i < 120; ++i) { m.Tick(s, in, kAK, false, w); in.jumpPressed = false; if (s.onGround && s.pos.y > 60.f) onTop = true; }
        std::printf("платформа 64 u, %s: %s\n", cj ? "crouch-jump " : "обычный    ", onTop ? "ВЗЯЛ" : "не достаёт");
    }
}

// Идеальный стрейф: поворачиваем взгляд так, чтобы wishdir был под оптимальным углом к скорости (держим только W).
static void strafeYaw(MoveState& s, const MovementConfig& c) {
    float sp = speed2D(s.vel);
    if (sp < 30.f) return;
    float phi = std::atan2(s.vel.x, -s.vel.z);
    float theta = std::acos(std::min(1.f, (c.airWishSpeedCap - 0.5f) / sp));
    s.yaw = phi + theta;
}

static void testBhop() {
    std::printf("\n== 3. Банихоп-цепочка (AK-47, идеальный тайминг: прыжок в тик приземления) ==\n");
    MovementSystem m; TestWorld w; MoveState s = grounded(); settle(m, s, w);
    InputState in; in.forward = true;
    for (int i = 0; i < 30; ++i) m.Tick(s, in, kAK, false, w);        // разгон до максимума
    std::printf("до прыжков: %.1f u/s\n", speed2D(s.vel));
    int hops = 0;
    for (int i = 0; i < 64 * 12 && hops < 10; ++i) {
        in.jumpPressed = s.onGround;                                  // нажимаем в момент, когда стоим на земле
        strafeYaw(s, m.config());
        MoveEvents ev = m.Tick(s, in, kAK, false, w);
        if (ev.jumped) { ++hops; std::printf("прыжок %2d: скорость %.1f u/s%s\n", hops, ev.speed2D, ev.bhopChained ? "  (цепочка)" : ""); }
    }
    std::printf("потолок bhopSpeedCap = %.0f u/s\n", m.config().bhopSpeedCap);

    std::printf("-- пропущенное окно: приземлились, стоим 12 тиков, прыгаем --\n");
    MoveState s2 = grounded(); settle(m, s2, w);
    InputState in2; in2.forward = true;
    for (int i = 0; i < 30; ++i) m.Tick(s2, in2, kAK, false, w);
    in2.jumpPressed = true; m.Tick(s2, in2, kAK, false, w); in2.jumpPressed = false;
    while (!s2.onGround) { strafeYaw(s2, m.config()); m.Tick(s2, in2, kAK, false, w); }
    std::printf("скорость при приземлении: %.1f u/s\n", speed2D(s2.vel));
    bool penalty = false;
    for (int i = 0; i < 12; ++i) { MoveEvents ev = m.Tick(s2, in2, kAK, false, w); penalty |= ev.bhopPenalty; }
    std::printf("через 12 тиков: %.1f u/s, штраф окна: %s (обрезка до %.0f%% от %.0f = %.1f)\n", speed2D(s2.vel), penalty ? "да" : "нет",
                m.config().landPenaltyFraction * 100.f, kAK.maxSpeed, m.config().landPenaltyFraction * kAK.maxSpeed);
}

static void testCounterStrafe() {
    std::printf("\n== 4. Контр-страйф (AK-47) ==\n");
    MovementSystem m; TestWorld w; MoveState s = grounded(); settle(m, s, w);
    s.yaw = 0.f;                                                      // вправо = +X
    InputState in; in.right = true;
    for (int i = 0; i < 40; ++i) m.Tick(s, in, kAK, false, w);
    float thr = m.config().accuracyThreshold * kAK.maxSpeed;
    std::printf("скорость перед торможением: %.1f u/s, порог точности (34%%): %.1f u/s\n", speed2D(s.vel), thr);
    InputState cs; cs.left = true;
    int ticks = -1;
    for (int i = 1; i <= 12; ++i) {
        m.Tick(s, cs, kAK, false, w);
        std::printf("  тик %2d: %7.1f u/s  %s\n", i, s.vel.x, m.IsAccurate(s, kAK, false) ? "точно" : "");
        if (ticks < 0 && std::fabs(s.vel.x) <= thr) ticks = i;
    }
    std::printf("до порога точности: %d тиков (~%.0f мс). Для сравнения — просто отпустить D:\n", ticks, ticks * 1000.f / 64.f);
    MoveState s2 = grounded(); settle(m, s2, w); InputState r; r.right = true;
    for (int i = 0; i < 40; ++i) m.Tick(s2, r, kAK, false, w);
    InputState none; int t2 = -1;
    for (int i = 1; i <= 40; ++i) { m.Tick(s2, none, kAK, false, w); if (t2 < 0 && speed2D(s2.vel) <= thr) t2 = i; }
    std::printf("  отпустить D: до порога %d тиков (~%.0f мс)\n", t2, t2 * 1000.f / 64.f);
}

static void testSpam() {
    std::printf("\n== 5. Спам прыжка (пробел каждый тик, 4 секунды) ==\n");
    for (float pen : {0.f, 0.2f, 1.0f}) {
        MovementConfig c; c.jumpSpamPenalty = pen;
        MovementSystem m(c); TestWorld w; MoveState s = grounded(); settle(m, s, w);
        InputState in; in.jumpPressed = true; in.forward = true; int jumps = 0;
        for (int i = 0; i < 64 * 4; ++i) { if (m.Tick(s, in, kAK, false, w).jumped) ++jumps; }
        std::printf("штраф за спам %.1f с: %d прыжков за 4 с\n", pen, jumps);
    }
    std::printf("(полный прыжок длится ~0.78 с, поэтому штраф 0.2 с ограничивает лишь микро-прыжки; 1.0 с — уже удлиняет паузу)\n");
}

static unsigned long long hashState(const MoveState& s) {
    unsigned long long h = 1469598103934665603ULL;
    const unsigned char* p = (const unsigned char*)&s.pos; for (size_t i = 0; i < sizeof(Vec3); ++i) h = (h ^ p[i]) * 1099511628211ULL;
    p = (const unsigned char*)&s.vel; for (size_t i = 0; i < sizeof(Vec3); ++i) h = (h ^ p[i]) * 1099511628211ULL;
    return h;
}

static void testDeterminism() {
    std::printf("\n== 6. Детерминизм ==\n");
    unsigned long long hs[2];
    for (int run = 0; run < 2; ++run) {
        MovementSystem m; TestWorld w; MoveState s = grounded();
        for (int i = 0; i < 2000; ++i) {
            InputState in; in.forward = (i / 7) % 3 != 0; in.right = (i / 11) % 2 == 0; in.jumpPressed = (i % 23) == 0;
            in.jumpHeld = (i % 23) < 5; in.crouchHeld = (i / 50) % 4 == 3; in.walkHeld = (i / 90) % 5 == 4;
            s.yaw = 0.01f * i;
            m.Tick(s, in, kAK, false, w);
        }
        hs[run] = hashState(s);
    }
    std::printf("хеш состояния после 2000 тиков: %016llx / %016llx -> %s\n", hs[0], hs[1], hs[0] == hs[1] ? "ОДИНАКОВО" : "РАЗЛИЧАЕТСЯ!");
}

int main() {
    std::printf("Movement test: tickrate %.0f, dt = %.5f с\n", MovementConfig{}.tickRate, 1.0 / MovementConfig{}.tickRate);
    testAcceleration(); testJumpHeight(); testBhop(); testCounterStrafe(); testSpam(); testDeterminism();
    return 0;
}
