#pragma once
// Типы модуля движения: ввод, состояние, события, интерфейс мира. Без зависимостей от игры/рендера.
#include <cstdint>
#include "Movement/MoveMath.h"

namespace mv {

// Ввод на ОДИН тик. Явно разделены «удерживается» (held) и «нажато в этом тике» (edge).
// Edge-флаги вызывающий код обязан «защёлкивать» между тиками (иначе нажатие между тиками потеряется).
struct InputState {
    bool forward = false, back = false, left = false, right = false;
    bool jumpHeld = false;
    bool jumpPressed = false;       // edge: нажата в этом тике
    bool jumpThrowPressed = false;  // edge: бинд jump-throw (прыжок + отложенное отпускание атаки)
    bool crouchHeld = false;
    bool walkHeld = false;          // Shift
    bool attack1Held = false;
    bool attack2Held = false;
};

// Коробка персонажа: origin в центре основания (ноги). Единицы u.
struct Hull {
    float halfWidth;
    float height;
};

struct MoveResult {
    Vec3 pos, vel;
    bool onGround = false;
    Vec3 groundNormal{0.f, 1.f, 0.f};
    bool hitCeiling = false;
    bool hitWall = false;
};

enum MoveFlags : uint32_t { kMoveNone = 0 };

// Узкий интерфейс мира. Модуль движения сам коллизий не считает.
class IWorldCollision {
public:
    virtual ~IWorldCollision() = default;
    // Продвинуть персонажа на dt с учётом коллизий; скорость вдоль упоров обнуляется (скольжение вдоль стен).
    virtual MoveResult MoveCharacter(const Vec3& pos, const Vec3& vel, float dt, const Hull& hull, uint32_t flags) = 0;
    // Свободно ли место (для вставания из приседа и т.п.).
    virtual bool IsFree(const Vec3& pos, const Hull& hull) const = 0;
};

// Скорость оружия (минимум, нужный движению). Добавление оружия не требует правки логики.
struct WeaponSpeed {
    const char* id = "";
    const char* name = "";
    float maxSpeed = 250.f;
    float maxSpeedScoped = 0.f;     // 0 — как maxSpeed (нет отдельной скорости в прицеле)
    bool isMelee = false;
};

struct MoveState {
    Vec3 pos, vel;                  // u, u/s
    float yaw = 0.f;                // рад; yaw=0 смотрит в -Z, положительный — вправо
    bool onGround = false;
    bool ducked = false;
    bool airLift = false;           // «ноги подтянуты» в воздухе (crouch-jump)
    // Счётчики в ТИКАХ (не секундах) — детерминизм
    int groundTicks = 0, airTicks = 0;
    int landTicks = 0;              // тиков с момента приземления
    bool landPending = false;       // ждём: прыгнет ли игрок в окне банихопа
    int bhopChain = 0;              // длина текущей цепочки прыжков
    int jumpCooldown = 0, jumpBuffer = 0, jumpThrowTicks = 0;
    uint32_t tick = 0;
};

struct MoveEvents {
    bool jumped = false;
    bool landed = false;
    bool bhopChained = false;       // прыжок в окне банихопа
    bool bhopPenalty = false;       // окно пропущено: скорость обрезана
    bool releaseAttack = false;     // jump-throw: пора отпустить атаку (бросить гранату)
    float fallSpeed = 0.f;          // u/s вниз в момент приземления
    float speed2D = 0.f;
};

} // namespace mv
