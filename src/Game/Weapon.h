#pragma once
// Оружие: характеристики (WeaponDef) и состояние (магазин, перезарядка, доставание, осмотр, трюковой спин).
#include <string>
#include <vector>
#include <glm/glm.hpp>

struct WeaponDef {
    std::string id, name, visual, model, texture;
    float damage = 20.f, headMul = 2.f, interval = 0.1f;
    int magSize = 30, reserve = 90;
    float reloadTime = 2.f;
    bool automatic = true;
    float baseSpread = 0.3f, moveSpread = 4.f, sprayInc = 0.1f, maxSpray = 2.f, range = 200.f;
    bool melee = false;
    float backstab = 1.f;
    float zoomFov = 0.f;
    float hipSpread = 0.f;
    int sound = 1;
    int price = 0;
    int slot = 0;
    int team = 0;
    int killReward = 300;
    float maxSpeed = 250.f;
    float maxSpeedScoped = 0.f;
    float penPower = 1.f;
    float rangeMod = 0.97f;
    float armorPen = 0.5f;
    glm::vec3 offset{0.22f, -0.22f, -0.45f}, rotation{0.f};
    float scale = 1.f;
    std::vector<glm::vec2> pattern;

    static std::vector<WeaponDef> loadAll(const std::string& path);
};

class Weapon {
public:
    explicit Weapon(WeaponDef d);

    void update(float dt);
    bool fire();
    bool startReload();
    void cancelReload();
    void startInspect();
    void startTrickSpin();
    void cancelInspect();
    void equip();
    void refill();

    const WeaponDef& def() const { return def_; }
    int ammo() const { return mag_; }
    int reserve() const { return reserve_; }
    bool reloading() const { return reloading_; }
    float reloadProgress() const;
    float sinceShot() const { return sinceShot_; }
    float equipProgress() const;
    bool inspecting() const { return inspectT_ >= 0.f; }
    float inspectProgress() const;
    bool trickSpinning() const { return trickSpinT_ >= 0.f; }
    float trickSpinProgress() const;
    int sprayIndex() const { return sprayIdx_; }
    glm::vec2 lastRecoil() const { return lastRecoil_; }

private:
    WeaponDef def_;
    int mag_, reserve_;
    float cooldown_ = 0.f, reloadTimer_ = 0.f, sinceShot_ = 10.f;
    float sinceEquip_ = 10.f, equipDur_ = 0.62f;
    float inspectT_ = -1.f, inspectDur_ = 2.20f;
    float trickSpinT_ = -1.f;
    bool reloading_ = false;
    int sprayIdx_ = 0;
    glm::vec2 lastRecoil_{0.f};
};