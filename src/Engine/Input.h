#pragma once
// Опрос ввода и захват курсора. update() вызывается раз в кадр.
#include <array>
#include <string>
#include <glm/glm.hpp>
#include "Engine/Settings.h"

class Input {
public:
    void update();
    void setCaptured(bool c);
    void setBindings(const std::array<int, kActionCount>& k);
    static std::string keyName(int key);
    bool captured() const { return captured_; }

    glm::vec2 move() const { return move_; }
    glm::vec2 look() const { return look_; }
    bool jump() const { return jump_; }
    bool jumpPressed() const { return jumpPressed_; }
    bool crouch() const { return crouch_; }
    bool quiet() const { return quiet_; }
    bool fireHeld() const { return fireHeld_; }
    bool firePressed() const { return firePressed_; }
    bool reloadPressed() const { return reload_; }
    bool inspectPressed() const { return inspect_; }
    int  weaponSlot() const { return slot_; }
    bool aimHeld() const { return aim_; }
    bool use() const { return use_; }
    bool buyPressed() const { return buy_; }
    void setToggles(bool aim, bool crouch) { toggleAim_ = aim; toggleCrouch_ = crouch; }
    void resetLatches() { aimLatch_ = crouchLatch_ = false; }
    bool nextWeapon() const { return next_; }
    bool escPressed() const { return esc_; }

private:
    glm::vec2 move_{0.f}, look_{0.f};
    bool jump_ = false, jumpPressed_ = false, crouch_ = false, quiet_ = false;
    bool fireHeld_ = false, firePressed_ = false, reload_ = false, inspect_ = false;
    bool next_ = false, esc_ = false, aim_ = false, use_ = false, buy_ = false;
    bool toggleAim_ = false, toggleCrouch_ = false, aimLatch_ = false, crouchLatch_ = false;
    int slot_ = 0;
    bool captured_ = false;
    std::array<int, kActionCount> keys_ = Settings::defaultKeys();
    bool wheelBound_ = false;
    int skip_ = 0;
};