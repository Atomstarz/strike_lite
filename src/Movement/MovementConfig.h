#pragma once
// Все константы движения в одном POD. Единицы — как в Source/CS: юниты (u), u/s, u/s^2.
// Значения по умолчанию — CS2. Можно задать кодом или загрузить из movement.cfg (key=value).
#include <string>

namespace mv {

struct MovementConfig {
    // --- Тик ---
    float tickRate = 64.f;              // Гц; dt = 1/tickRate. Источник правды для всей симуляции.

    // --- Земля ---
    float accelerate = 5.5f;            // sv_accelerate: за тик набираем accelerate*dt*max(accelWishSpeedFloor, wishspeed)
    float accelWishSpeedFloor = 250.f;  // как в CS:GO: иначе в приседе/на Shift трение сильнее ускорения
    float friction = 5.2f;              // sv_friction
    float stopSpeed = 80.f;             // sv_stopspeed: ниже этой скорости трение считается от неё
    float svMaxSpeed = 320.f;           // sv_maxspeed: абсолютный потолок скорости ходьбы
    float walkModifier = 0.52f;         // Shift (ходьба): доля от максимальной скорости оружия
    float duckModifier = 0.34f;         // присед: доля от максимальной скорости оружия
    float groundStickSpeed = 50.f;      // u/s вниз на земле — чтобы мир подтвердил контакт с полом

    // --- Воздух ---
    float airAccelerate = 12.f;         // sv_airaccelerate
    float airWishSpeedCap = 30.f;       // Source ограничивает wishspeed в воздухе 30 u/s (основа air-strafe)
    float gravity = 800.f;              // sv_gravity

    // --- Прыжок ---
    float jumpImpulse = 301.99f;        // даёт высоту прыжка ~57 u (v^2 / 2g)
    float crouchJumpLift = 12.f;        // подъём «ног» при приседе в воздухе: итоговая высота ~69 u
    float jumpSpamPenalty = 0.2f;       // с: минимальный интервал между прыжками (защита от спама)
    float jumpBuffer = 0.1f;            // с: нажатие прыжка до приземления «запоминается»
    float jumpThrowDelay = 0.1f;        // с: задержка отпускания атаки после прыжка (jump-throw)

    // --- Банихоп ---
    bool enableBunnyhopping = true;     // false: при прыжке скорость режется до preventBhopFactor * maxSpeed
    bool autoBunnyhopping = false;      // true: удержание прыжка = прыжок на каждом приземлении
    float bhopSpeedCap = 300.f;         // потолок горизонтальной скорости при банихопе (и в воздухе)
    float preventBhopFactor = 1.1f;     // как в CS:GO при sv_enablebunnyhopping 0
    float bhopWindow = 0.1f;            // с: окно после приземления, в котором прыжок не теряет скорость
    float landPenaltyFraction = 0.75f;  // пропустил окно: скорость режется до доли от maxSpeed оружия

    // --- Точность ---
    float accuracyThreshold = 0.34f;    // доля maxSpeed оружия, до которой стрельба точная
    float footstepSpeed = 135.f;        // u/s: быстрее — шаги слышны (Shift/присед — тихо)

    // --- Геометрия (единицы u; 40 u ~ 1 м) ---
    float hullHalfWidth = 14.f;
    float standHeight = 72.f;
    float duckHeight = 54.f;
    float eyeStand = 66.f;
    float eyeDuck = 46.f;

    // Загрузка/сохранение: простой формат key=value (имена как у cvar'ов CS).
    // LoadOrCreate: если файла нет — создаёт его со значениями по умолчанию.
    static MovementConfig LoadOrCreate(const std::string& path);
    bool LoadFromFile(const std::string& path);
    bool SaveToFile(const std::string& path) const;
};

} // namespace mv
