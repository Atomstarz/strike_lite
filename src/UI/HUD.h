#pragma once
// HUD: здоровье, броня, деньги, патроны, прицел (CS2), счёт, таймер, маркеры целей, лента убийств, указатель урона.
#include <string>
#include <vector>

struct FeedLine { std::string text; int kind; };
struct HudMarker { float x, y; std::string label; int kind; float frac; };

struct HudData {
    float hp = 100.f;
    int ammo = 0, reserve = 0;
    std::string weapon;
    bool reloading = false, melee = false, dead = false;
    float reloadProgress = 0.f, scopeAmt = 0.f;
    float spreadPx = 0.f;
    int chSize = 8, chThick = 2, chGap = 3, chColor = 0, chAlpha = 235;
    bool chDynamic = true, chDot = false, chOutline = true, chT = false;

    int armor = 0, money = 0;
    bool kit = false, playerAttack = true;
    int scoreAtk = 0, scoreDef = 0, roundNo = 1, roundsToWin = 6, kills = 0;
    int alliesAlive = 0, alliesTotal = 0, enemiesAlive = 0, enemiesTotal = 0;
    float timeLeft = 0.f;
    std::string modeName, hint, banner, subBanner, deathInfo, barLabel, objLabel;
    float bar = -1.f;
    float objFrac = -1.f;
    bool objGood = true;
    bool bombPlanted = false;
    float bombTime = 0.f;
    int phase = 1;
    float phaseTime = 0.f;
    std::vector<FeedLine> feed;
    std::vector<HudMarker> markers;
    int enemyColor = 0;
};

class HUD {
public:
    void reset();
    void update(float dt);
    void onHit(bool head, bool kill, bool wallbang = false);
    void onHurt(float relAngle);
    void draw(const HudData& d) const;
    void drawCrosshair(const HudData& d, int cx, int cy) const;
    static const char* crosshairColorName(int i);
    static const char* enemyColorName(int i);

private:
    struct Hurt { float rel, life; };
    std::vector<Hurt> hurts_;
    float hitT_ = 0.f;
    bool hitHead_ = false, hitKill_ = false, hitWall_ = false;
};