#pragma once
// Таблица максимальных скоростей оружия CS2 (u/s). Для копирования в свою игру / проверки.
#include <cstddef>
#include "Movement/MovementTypes.h"

namespace mv {

struct WeaponSpeedDef {
    const char* id;
    const char* name;
    float maxSpeed;
    float maxSpeedScoped;   // 0 — без отдельной скорости в прицеле
    bool isMelee;
};

extern const WeaponSpeedDef kCs2WeaponSpeeds[];
extern const size_t kCs2WeaponSpeedCount;

// Поиск по id; nullptr, если не найдено.
const WeaponSpeedDef* FindWeaponSpeed(const char* id);
inline WeaponSpeed ToWeaponSpeed(const WeaponSpeedDef& d) { return {d.id, d.name, d.maxSpeed, d.maxSpeedScoped, d.isMelee}; }

} // namespace mv
