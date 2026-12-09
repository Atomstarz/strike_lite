#include "Movement/WeaponSpeeds.h"
#include <cstring>

namespace mv {

// id, имя, maxSpeed, maxSpeedScoped, melee
const WeaponSpeedDef kCs2WeaponSpeeds[] = {
    // 250
    {"knife", "Knife", 250.f, 0.f, true}, {"c4", "C4", 250.f, 0.f, false}, {"healthshot", "Healthshot", 250.f, 0.f, false},
    // 245 — гранаты
    {"hegrenade", "HE Grenade", 245.f, 0.f, false}, {"flashbang", "Flashbang", 245.f, 0.f, false},
    {"smokegrenade", "Smoke Grenade", 245.f, 0.f, false}, {"decoy", "Decoy", 245.f, 0.f, false},
    {"molotov", "Molotov", 245.f, 0.f, false}, {"incgrenade", "Incendiary", 245.f, 0.f, false},
    // 240 — пистолеты и часть ПП
    {"cz75a", "CZ75-Auto", 240.f, 0.f, false}, {"elite", "Dual Berettas", 240.f, 0.f, false},
    {"fiveseven", "Five-SeveN", 240.f, 0.f, false}, {"glock", "Glock-18", 240.f, 0.f, false},
    {"mac10", "MAC-10", 240.f, 0.f, false}, {"mp9", "MP9", 240.f, 0.f, false},
    {"hkp2000", "P2000", 240.f, 0.f, false}, {"p250", "P250", 240.f, 0.f, false},
    {"bizon", "PP-Bizon", 240.f, 0.f, false}, {"tec9", "Tec-9", 240.f, 0.f, false},
    {"usp_silencer", "USP-S", 240.f, 0.f, false},
    // 235
    {"mp5sd", "MP5-SD", 235.f, 0.f, false},
    // 230
    {"deagle", "Desert Eagle", 230.f, 0.f, false}, {"p90", "P90", 230.f, 0.f, false},
    {"ssg08", "SSG 08", 230.f, 0.f, false}, {"ump45", "UMP-45", 230.f, 0.f, false}, {"taser", "Zeus x27", 230.f, 0.f, false},
    // 225
    {"m4a1_silencer", "M4A1-S", 225.f, 0.f, false}, {"m4a1", "M4A4", 225.f, 0.f, false}, {"mag7", "MAG-7", 225.f, 0.f, false},
    // 220 (AUG в прицеле — 150)
    {"aug", "AUG", 220.f, 150.f, false}, {"famas", "FAMAS", 220.f, 0.f, false},
    {"mp7", "MP7", 220.f, 0.f, false}, {"nova", "Nova", 220.f, 0.f, false},
    // 215
    {"ak47", "AK-47", 215.f, 0.f, false}, {"g3sg1", "G3SG1", 215.f, 0.f, false}, {"galilar", "Galil AR", 215.f, 0.f, false},
    {"scar20", "SCAR-20", 215.f, 0.f, false}, {"xm1014", "XM1014", 215.f, 0.f, false},
    // 210
    {"sg556", "SG 553", 210.f, 0.f, false}, {"sawedoff", "Sawed-Off", 210.f, 0.f, false},
    // 200 (AWP в прицеле — 100)
    {"awp", "AWP", 200.f, 100.f, false},
    // остальные
    {"m249", "M249", 195.f, 0.f, false}, {"revolver", "R8 Revolver", 180.f, 0.f, false}, {"negev", "Negev", 150.f, 0.f, false},
};
const size_t kCs2WeaponSpeedCount = sizeof(kCs2WeaponSpeeds) / sizeof(kCs2WeaponSpeeds[0]);

const WeaponSpeedDef* FindWeaponSpeed(const char* id) {
    for (size_t i = 0; i < kCs2WeaponSpeedCount; ++i)
        if (std::strcmp(kCs2WeaponSpeeds[i].id, id) == 0) return &kCs2WeaponSpeeds[i];
    return nullptr;
}

} // namespace mv
