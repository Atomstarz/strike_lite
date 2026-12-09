#include "Game/Player.h"
#include <algorithm>
#include <cmath>
#include "Engine/Input.h"
#include "Game/Level.h"
#include "Math/Geometry.h"

namespace {
// Адаптер: коллизии игры (метры, Level) -> интерфейс модуля движения (юниты).
class LevelCollision : public mv::IWorldCollision {
public:
    explicit LevelCollision(const Level& lv) : lv_(lv) {}
    mv::MoveResult MoveCharacter(const mv::Vec3& pos, const mv::Vec3& vel, float dt, const mv::Hull& hull, uint32_t) override {
        const float k = Player::kUnits;
        glm::vec3 p(pos.x / k, pos.y / k, pos.z / k), v(vel.x / k, vel.y / k, vel.z / k);
        bool ground = lv_.move(p, v, hull.halfWidth / k, hull.height / k, dt);
        mv::MoveResult r;
        r.pos = {p.x * k, p.y * k, p.z * k};
        r.vel = {v.x * k, v.y * k, v.z * k};
        r.onGround = ground;
        return r;
    }
    bool IsFree(const mv::Vec3& pos, const mv::Hull& hull) const override {
        const float k = Player::kUnits;
        return !lv_.overlapsAny(makeBody(glm::vec3(pos.x / k, pos.y / k, pos.z / k), hull.halfWidth / k, hull.height / k));
    }
private:
    const Level& lv_;
};
}

void Player::reset(const glm::vec3& spawn) {
    ms_ = mv::MoveState{};
    ms_.pos = {spawn.x * kUnits, spawn.y * kUnits, spawn.z * kUnits};
    ms_.onGround = true;
    pos = spawn; vel = glm::vec3(0.f);
    yaw = 0.f; pitch = 0.f; punchPitch = punchYaw = 0.f;
    hp = 100.f; onGround = true; crouching = false; quiet = false;
    crouchAmt_ = 0.f; landNoiseTicks_ = 0; noise = 0.f; walkHeld_ = false;
    for (auto& w : weapons) w.refill();
    scoped = false; frozen = false;
    current = -1;                                   // выбрать лучшее оружие из имеющегося
    for (int slot = 0; slot <= 2 && current < 0; ++slot)
        for (int i = 0; i < (int)weapons.size(); ++i)
            if (owned[i] && weapons[i].def().slot == slot) { current = i; break; }
    if (current < 0) current = 0;
    weapons[current].equip();
}

glm::vec3 Player::eyePos() const {
    if (!alive()) return pos + glm::vec3(0.f, 0.3f, 0.f);   // труп: камера у земли
    const mv::MovementConfig& c = move_.config();
    return pos + glm::vec3(0.f, (c.eyeStand + (c.eyeDuck - c.eyeStand) * crouchAmt_) / kUnits, 0.f);
}
glm::vec3 Player::aimDir() const { return forwardFromAngles(viewYaw(), viewPitch()); }
float Player::speed2d() const { return std::sqrt(vel.x * vel.x + vel.z * vel.z); }
float Player::height() const { return (crouching ? move_.config().duckHeight : move_.config().standHeight) / kUnits; }

mv::WeaponSpeed Player::weaponSpeed() const {
    const WeaponDef& d = weapon().def();
    return {d.id.c_str(), d.name.c_str(), d.maxSpeed, d.maxSpeedScoped, d.melee};
}
float Player::maxSpeedNow() const { return move_.GetMaxSpeed(weaponSpeed(), scoped, crouching, walkHeld_); }

void Player::addPunch(const glm::vec2& pitchYawDeg) {
    punchPitch += glm::radians(pitchYawDeg.x);
    punchYaw += glm::radians(pitchYawDeg.y);
}

void Player::switchTo(int idx) {
    if (idx < 0 || idx >= (int)weapons.size() || idx == current || !owned[idx]) return;
    weapons[current].cancelReload();
    weapons[current].cancelInspect();
    current = idx;
    weapons[current].equip();
}

void Player::setLoadout(const std::vector<WeaponDef>& defs) {
    weapons.clear();
    for (const auto& d : defs) weapons.emplace_back(d);
    resetLoadout();
    current = 0;
    for (int i = 0; i < (int)weapons.size(); ++i) if (owned[i] && weapons[i].def().slot == 1) current = i;
}

void Player::resetLoadout() {
    owned.assign(weapons.size(), false);
    for (size_t i = 0; i < weapons.size(); ++i) owned[i] = weapons[i].def().price == 0;
    armor = 0.f; kit = false;
}

void Player::giveWeapon(int idx) {
    if (idx < 0 || idx >= (int)weapons.size()) return;
    for (size_t j = 0; j < weapons.size(); ++j)
        if (weapons[j].def().slot == weapons[idx].def().slot) owned[j] = false;
    owned[idx] = true;
    weapons[idx].refill();
    switchTo(idx);
}

void Player::selectSlot(int slotType) {
    for (int i = 0; i < (int)weapons.size(); ++i)
        if (owned[i] && weapons[i].def().slot == slotType) { switchTo(i); return; }
}

void Player::nextOwned() {
    int n = (int)weapons.size();
    for (int k = 1; k < n; ++k) { int i = (current + k) % n; if (owned[i]) { switchTo(i); return; } }
}

// Разброс: до 34% максимальной скорости оружия стрельба точная (стоя, присед, контр-страйф);
// выше порога штраф растёт линейно до полного на беге. Ходьба на Shift (52%) штрафуется слабо.
float Player::spreadDeg() const {
    const WeaponDef& d = weapon().def();
    float s = d.baseSpread;
    s += move_.MoveInaccuracy01(ms_, weaponSpeed(), scoped) * d.moveSpread;
    if (!onGround) s += 2.f;                                  // в воздухе дополнительно (скорость уже даёт полный штраф)
    if (d.zoomFov > 0.f && !scoped) s += d.hipSpread;
    if (crouching && onGround) s *= 0.6f;                     // присед повышает точность
    s += std::min(weapon().sprayIndex() * d.sprayInc, d.maxSpray);
    return s;
}

void Player::updateView(const Input& in, float dt, float sens, bool invertY) {
    if (alive()) {
        yaw += glm::radians(in.look().x * sens);
        pitch -= glm::radians(in.look().y * sens * (invertY ? -1.f : 1.f));
    }
    pitch = std::clamp(pitch, glm::radians(-89.f), glm::radians(89.f));
    float k = 1.f - std::exp(-2.5f * dt);          // плавный возврат отдачи
    punchPitch -= punchPitch * k;
    punchYaw -= punchYaw * k;
    crouchAmt_ += ((crouching ? 1.f : 0.f) - crouchAmt_) * std::min(1.f, 10.f * dt);   // плавная высота камеры
    walkHeld_ = in.quiet() && alive();
    quiet = walkHeld_;
    for (auto& w : weapons) w.update(dt);
}

void Player::tick(const mv::InputState& inIn, const Level& lv) {
    mv::InputState in = inIn;
    if (!alive() || frozen) {                       // управление отключено, физика (гравитация, трение) продолжается
        in.forward = in.back = in.left = in.right = false;
        in.jumpHeld = in.jumpPressed = in.jumpThrowPressed = false;
        if (!alive()) in.crouchHeld = false;
    }
    LevelCollision world(lv);
    ms_.yaw = yaw;
    mv::MoveEvents ev = move_.Tick(ms_, in, weaponSpeed(), scoped, world);

    pos = glm::vec3(ms_.pos.x / kUnits, ms_.pos.y / kUnits, ms_.pos.z / kUnits);
    vel = glm::vec3(ms_.vel.x / kUnits, ms_.vel.y / kUnits, ms_.vel.z / kUnits);
    onGround = ms_.onGround;
    crouching = ms_.ducked;

    // Шум для ботов: приземление и бег слышны; ходьба на Shift и присед — тихо
    if (ev.landed && ev.fallSpeed > 200.f) landNoiseTicks_ = 26;
    else if (landNoiseTicks_ > 0) --landNoiseTicks_;
    noise = landNoiseTicks_ > 0 ? 14.f : ((ms_.onGround && ev.speed2D > move_.config().footstepSpeed) ? 12.f : 0.f);
}
