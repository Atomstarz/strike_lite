#include "Game/Weapon.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include "Math/Rng.h"

namespace {

const char* kDefaultCfg = R"CFG(# cfg_version=4
# weapons.cfg - арсенал игры. Правьте и перезапускайте игру.
# Оружие выбирается клавишами 1..N в порядке секций. Колесо мыши / Q - следующее.

[ak47]
penetration=1.3
range_mod=0.985
max_speed=215
max_speed_scoped=0
armor_pen=0.5
price=2700
slot=primary
team=attack
kill_reward=300
name=AK-47
visual=ak47
model=
texture=
offset=0.22 -0.22 -0.45
rotation=0 0 0
scale=1
sound=rifle
damage=36
head_mul=4
interval=0.10
mag=30
reserve=90
reload=2.5
auto=1
spread=0.30
move_spread=5.0
spray_inc=0.09
max_spray=2.4
range=200
recoil_pitch=1.25
recoil_ramp=12
recoil_yaw=0.8
recoil_drift=0.02

[m4]
penetration=1.0
range_mod=0.985
max_speed=225
max_speed_scoped=0
armor_pen=0.5
price=3100
slot=primary
team=defend
kill_reward=300
name=M4
visual=m4
model=
texture=
offset=0.22 -0.22 -0.45
rotation=0 0 0
scale=1
sound=rifle
damage=31
head_mul=4
interval=0.09
mag=30
reserve=90
reload=2.3
auto=1
spread=0.22
move_spread=4.0
spray_inc=0.07
max_spray=1.8
range=200
recoil_pitch=0.85
recoil_ramp=10
recoil_yaw=0.45
recoil_drift=0.0

[mosin]
penetration=2.0
range_mod=0.995
max_speed=200
max_speed_scoped=100
armor_pen=0.975
price=4750
slot=primary
team=both
kill_reward=100
name=Mosin
visual=mosin
model=
texture=
offset=0.20 -0.24 -0.40
rotation=0 0 0
scale=1
sound=sniper
damage=115
head_mul=2
interval=1.4
mag=5
reserve=25
reload=3.2
auto=0
spread=0.02
move_spread=7.0
hip_spread=3.0
spray_inc=0
max_spray=0
range=300
recoil_pitch=4.5
recoil_ramp=1
recoil_yaw=0.3
zoom_fov=22

[pistol]
penetration=0.6
range_mod=0.95
max_speed=240
max_speed_scoped=0
armor_pen=0.5
price=0
slot=secondary
team=both
kill_reward=300
name=Pistol
visual=pistol
model=
texture=
offset=0.20 -0.20 -0.40
rotation=0 0 0
scale=1
sound=pistol
damage=28
head_mul=3
interval=0.18
mag=12
reserve=36
reload=1.6
auto=0
spread=0.35
move_spread=3.5
spray_inc=0.5
max_spray=2.5
range=150
recoil_pitch=1.7
recoil_ramp=1
recoil_yaw=0.25

[knife]
penetration=0
range_mod=1
max_speed=250
max_speed_scoped=0
armor_pen=0.5
price=0
slot=melee
team=both
kill_reward=1500
name=Karambit
visual=karambit
model=
texture=
offset=0.17 -0.01 -0.49
rotation=0 0 0
scale=0.94
sound=knife
melee=1
damage=40
head_mul=1
backstab=2.5
interval=0.55
range=2.3
)CFG";

using Section = std::map<std::string, std::string>;

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

std::vector<std::pair<std::string, Section>> parse(std::istream& in) {
    std::vector<std::pair<std::string, Section>> out;
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        if (line[0] == '[') {
            auto e = line.find(']');
            if (e != std::string::npos) out.push_back({trim(line.substr(1, e - 1)), {}});
            continue;
        }
        auto eq = line.find('=');
        if (eq == std::string::npos || out.empty()) continue;
        out.back().second[trim(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return out;
}

WeaponDef build(const std::string& id, const Section& kv) {
    auto S = [&](const char* k, const std::string& def) { auto it = kv.find(k); return it == kv.end() ? def : it->second; };
    auto F = [&](const char* k, float def) { auto it = kv.find(k); if (it == kv.end()) return def; try { return std::stof(it->second); } catch (...) { return def; } };
    auto I = [&](const char* k, int def) { return (int)std::lround(F(k, (float)def)); };
    auto V = [&](const char* k, glm::vec3 def) {
        auto it = kv.find(k); if (it == kv.end()) return def;
        std::istringstream ss(it->second); float x, y, z;
        if (ss >> x >> y >> z) return glm::vec3(x, y, z);
        return def;
    };
    WeaponDef d;
    d.id = id; d.name = S("name", id); d.visual = S("visual", id);
    d.model = S("model", ""); d.texture = S("texture", "");
    d.damage = F("damage", 20.f); d.headMul = F("head_mul", 2.f); d.interval = std::max(0.02f, F("interval", 0.1f));
    d.magSize = std::max(1, I("mag", 30)); d.reserve = std::max(0, I("reserve", 90));
    d.reloadTime = std::max(0.1f, F("reload", 2.f)); d.automatic = I("auto", 1) != 0;
    d.baseSpread = F("spread", 0.3f); d.moveSpread = F("move_spread", 4.f); d.sprayInc = F("spray_inc", 0.1f);
    d.maxSpray = F("max_spray", 2.f); d.range = F("range", 200.f);
    d.melee = I("melee", 0) != 0; d.backstab = F("backstab", 1.f);
    d.zoomFov = F("zoom_fov", 0.f); d.hipSpread = F("hip_spread", 0.f);
    std::string snd = S("sound", "rifle");
    d.sound = snd == "pistol" ? 0 : snd == "sniper" ? 2 : snd == "knife" ? 3 : 1;
    d.penPower = F("penetration", 1.f); d.rangeMod = std::clamp(F("range_mod", 0.97f), 0.5f, 1.f);
    d.maxSpeed = F("max_speed", 250.f); d.maxSpeedScoped = F("max_speed_scoped", 0.f); d.armorPen = std::clamp(F("armor_pen", 0.5f), 0.f, 1.f);
    d.price = I("price", 0); d.killReward = I("kill_reward", 300);
    std::string sl = S("slot", "primary"), tm = S("team", "both");
    d.slot = sl == "secondary" ? 1 : sl == "melee" ? 2 : 0;
    d.team = tm == "attack" ? 1 : tm == "defend" ? 2 : 0;
    d.offset = V("offset", d.offset); d.rotation = V("rotation", glm::vec3(0.f)); d.scale = F("scale", 1.f);
    if (d.melee) { d.magSize = 1; d.reserve = 0; d.automatic = false; d.pattern = {{0.f, 0.f}}; return d; }

    float rp = F("recoil_pitch", 1.f), ramp = F("recoil_ramp", 10.f), yaw = F("recoil_yaw", 0.4f), drift = F("recoil_drift", 0.f);
    int len = std::clamp(d.magSize, 3, 60);
    for (int i = 0; i < len; ++i) {
        float pitch = i < ramp ? rp : rp * 0.45f;
        float y = i < 4 ? 0.f : yaw * std::sin((i - 4) * 0.45f) + drift * (i - 4);
        d.pattern.push_back({pitch, y});
    }
    return d;
}

} // namespace

std::vector<WeaponDef> WeaponDef::loadAll(const std::string& path) {
    {
        std::ifstream test(std::filesystem::u8path(path));
        std::string content((std::istreambuf_iterator<char>(test)), std::istreambuf_iterator<char>());
        if (!test.is_open() || content.find("cfg_version=4") == std::string::npos) {
            if (test.is_open() && !content.empty()) {
                test.close();
                std::error_code ec;
                std::filesystem::rename(std::filesystem::u8path(path), std::filesystem::u8path(path + ".old"), ec);
            }
            std::ofstream out(std::filesystem::u8path(path));
            out << kDefaultCfg;
        }
    }
    std::vector<WeaponDef> defs;
    std::istringstream defStream(kDefaultCfg);
    auto defaults = parse(defStream);
    std::ifstream f(std::filesystem::u8path(path));
    for (auto& [id, kv] : parse(f)) {
        Section merged;
        for (auto& [did, dkv] : defaults) if (did == id) merged = dkv;
        for (auto& [k, v] : kv) merged[k] = v;
        defs.push_back(build(id, merged));
    }
    if (defs.empty()) {
        std::istringstream ss(kDefaultCfg);
        for (auto& [id, kv] : parse(ss)) defs.push_back(build(id, kv));
    }
    return defs;
}

Weapon::Weapon(WeaponDef d) : def_(std::move(d)), mag_(def_.magSize), reserve_(def_.reserve) {
    if (def_.visual == "karambit") { equipDur_ = 0.72f; inspectDur_ = 2.80f; }
    else if (def_.visual == "mosin") { equipDur_ = 0.80f; inspectDur_ = 2.30f; }
    else if (def_.visual == "pistol") { equipDur_ = 0.46f; inspectDur_ = 1.90f; }
    else { equipDur_ = 0.62f; inspectDur_ = 2.20f; }
}

void Weapon::update(float dt) {
    cooldown_ = std::max(0.f, cooldown_ - dt);
    sinceShot_ += dt;
    sinceEquip_ += dt;
    if (sinceShot_ > 0.35f + def_.interval) sprayIdx_ = 0;
    if (reloading_) {
        reloadTimer_ -= dt;
        if (reloadTimer_ <= 0.f) {
            int take = std::min(def_.magSize - mag_, reserve_);
            mag_ += take; reserve_ -= take;
            reloading_ = false;
        }
    }
    if (inspectT_ >= 0.f) {
        inspectT_ += dt;
        if (inspectT_ >= inspectDur_) inspectT_ = -1.f;
    }
    if (trickSpinT_ >= 0.f) {
        trickSpinT_ += dt;
        if (trickSpinT_ >= 0.42f) trickSpinT_ = -1.f;
    }
}

bool Weapon::fire() {
    if (cooldown_ > 0.f || reloading_ || mag_ <= 0) return false;
    if (!def_.melee) --mag_;
    cooldown_ = def_.interval;
    sinceShot_ = 0.f;
    inspectT_ = -1.f;
    trickSpinT_ = -1.f;
    size_t i = std::min<size_t>((size_t)sprayIdx_, def_.pattern.size() - 1);
    lastRecoil_ = def_.pattern[i];
    if (!def_.automatic && !def_.melee) lastRecoil_.y += rng::range(-0.2f, 0.2f);
    ++sprayIdx_;
    return true;
}

bool Weapon::startReload() {
    if (def_.melee || reloading_ || mag_ == def_.magSize || reserve_ <= 0) return false;
    reloading_ = true;
    reloadTimer_ = def_.reloadTime;
    inspectT_ = -1.f;
    trickSpinT_ = -1.f;
    return true;
}

void Weapon::cancelReload() { reloading_ = false; }
void Weapon::startInspect() {
    if (reloading_) return;
    trickSpinT_ = -1.f;
    inspectT_ = 0.f;
}
void Weapon::startTrickSpin() {
    if (!def_.melee) return;
    inspectT_ = -1.f;
    trickSpinT_ = 0.f;
}
void Weapon::cancelInspect() { inspectT_ = -1.f; trickSpinT_ = -1.f; }
void Weapon::equip() {
    cooldown_ = def_.melee ? 0.25f : 0.35f;
    sprayIdx_ = 0;
    sinceEquip_ = 0.f;
    inspectT_ = -1.f;
    trickSpinT_ = -1.f;
}
void Weapon::refill() {
    mag_ = def_.magSize; reserve_ = def_.reserve;
    reloading_ = false; cooldown_ = 0.f; sprayIdx_ = 0;
    sinceShot_ = 10.f; sinceEquip_ = 10.f; inspectT_ = -1.f; trickSpinT_ = -1.f;
}
float Weapon::reloadProgress() const {
    return reloading_ ? std::clamp(1.f - reloadTimer_ / def_.reloadTime, 0.f, 1.f) : 0.f;
}
float Weapon::equipProgress() const {
    return std::clamp(sinceEquip_ / equipDur_, 0.f, 1.f);
}
float Weapon::inspectProgress() const {
    return inspectT_ >= 0.f ? std::clamp(inspectT_ / inspectDur_, 0.f, 1.f) : 0.f;
}
float Weapon::trickSpinProgress() const {
    return trickSpinT_ >= 0.f ? std::clamp(trickSpinT_ / 0.42f, 0.f, 1.f) : 0.f;
}