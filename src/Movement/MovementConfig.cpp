#include "Movement/MovementConfig.h"
#include <filesystem>
#include <fstream>
#include <string>

namespace mv {
namespace {

struct FloatKey { const char* name; float MovementConfig::*field; };
struct BoolKey { const char* name; bool MovementConfig::*field; };

const FloatKey kFloats[] = {
    {"tick_rate", &MovementConfig::tickRate},
    {"sv_accelerate", &MovementConfig::accelerate},
    {"accel_wishspeed_floor", &MovementConfig::accelWishSpeedFloor},
    {"sv_friction", &MovementConfig::friction},
    {"sv_stopspeed", &MovementConfig::stopSpeed},
    {"sv_maxspeed", &MovementConfig::svMaxSpeed},
    {"walk_modifier", &MovementConfig::walkModifier},
    {"duck_modifier", &MovementConfig::duckModifier},
    {"ground_stick_speed", &MovementConfig::groundStickSpeed},
    {"sv_airaccelerate", &MovementConfig::airAccelerate},
    {"air_wishspeed_cap", &MovementConfig::airWishSpeedCap},
    {"sv_gravity", &MovementConfig::gravity},
    {"jump_impulse", &MovementConfig::jumpImpulse},
    {"crouch_jump_lift", &MovementConfig::crouchJumpLift},
    {"jump_spam_penalty", &MovementConfig::jumpSpamPenalty},
    {"jump_buffer", &MovementConfig::jumpBuffer},
    {"jump_throw_delay", &MovementConfig::jumpThrowDelay},
    {"bhop_speed_cap", &MovementConfig::bhopSpeedCap},
    {"prevent_bhop_factor", &MovementConfig::preventBhopFactor},
    {"bhop_window", &MovementConfig::bhopWindow},
    {"land_penalty_fraction", &MovementConfig::landPenaltyFraction},
    {"accuracy_threshold", &MovementConfig::accuracyThreshold},
    {"footstep_speed", &MovementConfig::footstepSpeed},
    {"hull_half_width", &MovementConfig::hullHalfWidth},
    {"stand_height", &MovementConfig::standHeight},
    {"duck_height", &MovementConfig::duckHeight},
    {"eye_stand", &MovementConfig::eyeStand},
    {"eye_duck", &MovementConfig::eyeDuck},
};
const BoolKey kBools[] = {
    {"sv_enablebunnyhopping", &MovementConfig::enableBunnyhopping},
    {"sv_autobunnyhopping", &MovementConfig::autoBunnyhopping},
};

} // namespace

bool MovementConfig::LoadFromFile(const std::string& path) {
    std::ifstream f(std::filesystem::u8path(path));
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        try {
            for (const auto& e : kFloats) if (k == e.name) this->*e.field = std::stof(v);
            for (const auto& e : kBools) if (k == e.name) this->*e.field = std::stoi(v) != 0;
        } catch (...) {}
    }
    if (tickRate < 1.f) tickRate = 64.f;      // защита от нулевого/мусорного тика
    return true;
}

bool MovementConfig::SaveToFile(const std::string& path) const {
    std::ofstream f(std::filesystem::u8path(path), std::ios::trunc);
    if (!f) return false;
    f << "# movement.cfg - константы движения (единицы Source: u, u/s). Значения по умолчанию - CS2.\n"
         "# 40 u ~ 1 метр. Перезапустите игру после правки.\n";
    for (const auto& e : kFloats) f << e.name << "=" << this->*e.field << "\n";
    for (const auto& e : kBools) f << e.name << "=" << (this->*e.field ? 1 : 0) << "\n";
    return true;
}

MovementConfig MovementConfig::LoadOrCreate(const std::string& path) {
    MovementConfig c;
    if (!c.LoadFromFile(path)) c.SaveToFile(path);
    return c;
}

} // namespace mv
