#pragma once
// Система движения в стиле CS2/Source. Чистая логика: не знает про клавиатуру, рендер и физический движок.
// Детерминизм: фиксированный dt = 1/tickRate, никаких rand/time/FPS; счётчики — в тиках.
// Порядок тика (как в Source PlayerMove): приседание -> прыжок -> трение/ускорение (земля) или
// воздушное ускорение -> гравитация (половинный шаг до и после) -> коллизии -> приземление.
#include "Movement/MovementConfig.h"
#include "Movement/MovementTypes.h"

namespace mv {

class MovementSystem {
public:
    explicit MovementSystem(const MovementConfig& cfg = MovementConfig{}) : cfg_(cfg) {}

    const MovementConfig& config() const { return cfg_; }
    float tickDt() const { return 1.f / cfg_.tickRate; }

    // Один шаг симуляции. jumpSubtickFraction — точка расширения sub-tick:
    // доля тика (0..1), в которой пришло нажатие прыжка; -1 = не используется.
    MoveEvents Tick(MoveState& st, const InputState& in, const WeaponSpeed& weapon, bool aiming,
                    IWorldCollision& world, float jumpSubtickFraction = -1.f) const;

    // Максимальная скорость с учётом оружия, прицела, приседа и ходьбы (Shift).
    // Присед и ходьба не складываются: берётся меньший множитель (как в CS).
    float GetMaxSpeed(const WeaponSpeed& weapon, bool isAiming, bool isDucking, bool isWalking) const;

    // Точность стрельбы: 0 — идеально (скорость <= 34% maxSpeed оружия), 1 — бег на полной скорости.
    // Между порогом и максимумом растёт линейно: ходьба на Shift (52%) штрафуется слабо, бег — полностью.
    float MoveInaccuracy01(const MoveState& st, const WeaponSpeed& weapon, bool isAiming) const;
    bool IsAccurate(const MoveState& st, const WeaponSpeed& weapon, bool isAiming) const;

private:
    MovementConfig cfg_;
};

} // namespace mv
