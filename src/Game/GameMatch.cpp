// Правила матча: команды, экономика, режимы (разминирование / пуш / защита базы), боты, бомба + 1v1 UDP.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "Game/Game.h"
#include "Engine/Log.h"
#include "raylib.h"
#include "Math/Rng.h"

namespace {
constexpr int kMaxMoney = 16000;
constexpr float kPanSign = 1.f;
const char* kNames[] = {"You", "Ivan", "Max", "Alex", "Dima", "Oleg", "Sasha", "Nikita", "Pavel", "Egor", "Artem"};

template <class... A> std::string fmt(const char* f, A... a) { char b[128]; std::snprintf(b, sizeof b, f, a...); return b; }
float yawTo(const glm::vec3& d) { return std::atan2(d.x, -d.z); }
glm::vec3 around(const glm::vec3& c, float r) {
    float a = rng::range(0.f, 2.f * kPi), d = r * std::sqrt(rng::range(0.f, 1.f));
    return {c.x + d * std::cos(a), 0.f, c.z + d * std::sin(a)};
}
float flatDist(const glm::vec3& a, const glm::vec3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
}

Enemy* Game::botById(int id) { for (auto& e : enemies_) if (e.id == id) return &e; return nullptr; }
const Enemy* Game::botById(int id) const { for (const auto& e : enemies_) if (e.id == id) return &e; return nullptr; }
int Game::teamOf(int id) const { if (id == 0) return playerTeam_; const Enemy* e = botById(id); return e ? e->team : -1; }
std::string Game::nameOf(int id) const { return kNames[std::clamp(id, 0, 10)]; }
std::string Game::weaponNameOf(int id) const {
    if (id == 0) return player_.weapon().def().name;
    const Enemy* e = botById(id);
    if (!e || !e->rifle) return "Pistol";
    return e->team == kAttack ? "AK-47" : "M4";
}
int Game::aliveCount(int team) const {
    int n = (team == playerTeam_ && player_.alive()) ? 1 : 0;
    for (const auto& e : enemies_) if (e.team == team && e.alive()) ++n;
    return n;
}
float Game::panFor(const glm::vec3& src) const {
    glm::vec3 d = src - player_.pos;
    float rel = wrapAngle(yawTo(d) - player_.viewYaw());
    return std::clamp(0.5f + 0.5f * std::sin(rel) * kPanSign, 0.f, 1.f);
}
void Game::addMoney(int id, int amount) {
    if (id == 0) money_ = std::clamp(money_ + amount, 0, kMaxMoney);
    else if (Enemy* e = botById(id)) e->money = std::clamp(e->money + amount, 0, kMaxMoney);
}

void Game::loadMap(int id) {
    id = std::clamp(id, 0, Level::kMapCount - 1);
    level_ = Level(id);
    nav_.rebuild();
    mapId_ = id;
    Log::Write("INFO", "Map: %s", Level::mapName(id));
}

void Game::applyRules(bool mp) {
    const Settings& c = settings_;
    rules_.freezeTime = c.ruleFreeze > 0 ? (float)c.ruleFreeze : (mp ? 6.f : 10.f);
    rules_.roundEndTime = 5.f;
    rules_.roundTime = (float)c.ruleRoundTime;                       // 0 = по режиму
    rules_.startMoney = c.ruleStartMoney > 0 ? c.ruleStartMoney : (mp ? 3500 : 800);
    rules_.rewardMul = c.ruleRewardPct / 100.f;
    rules_.plantTime = (float)c.rulePlantTime;
    rules_.bombTime = (float)c.ruleBombTime;
    rules_.defuseTime = (float)c.ruleDefuseTime;
    rules_.defuseKitTime = std::max(1.f, std::round(c.ruleDefuseTime * 0.6f));
    rules_.captureTime = (float)c.ruleCaptureTime;
    rules_.coreMax = (float)c.ruleCoreHp;
    Log::Write("INFO", "Rules: round=%s freeze=%.0f money=%d reward=%d%% bomb=%.0f plant=%.0f defuse=%.0f capture=%.0f core=%.0f",
               c.ruleRoundTime > 0 ? std::to_string(c.ruleRoundTime).c_str() : "auto", rules_.freezeTime, rules_.startMoney,
               c.ruleRewardPct, rules_.bombTime, rules_.plantTime, rules_.defuseTime, rules_.captureTime, rules_.coreMax);
}

int Game::reward(int base) const { return (int)std::lround(base * rules_.rewardMul); }

void Game::startMatch() {
    leaveMp();
    loadMap(settings_.map);
    applyRules(false);
    mode_ = (Mode)settings_.mode;
    playerTeam_ = settings_.side == 0 ? kAttack : kDefend;
    roundsToWin_ = settings_.roundsToWin;
    scoreAtk_ = scoreDef_ = roundNo_ = lossAtk_ = lossDef_ = kills_ = 0;
    matchWinner_ = -1; money_ = rules_.startMoney; playerDiedLastRound_ = true;
    player_.resetLoadout();
    static const float kDiff[3] = {0.7f, 1.0f, 1.35f};
    enemies_.clear();
    int id = 1;
    for (int i = 0; i < settings_.allyBots; ++i) enemies_.emplace_back(glm::vec3(0.f), kDiff[settings_.difficulty], playerTeam_, id++);
    for (int i = 0; i < settings_.enemyBots; ++i) enemies_.emplace_back(glm::vec3(0.f), kDiff[settings_.difficulty], 1 - playerTeam_, id++);
    for (auto& e : enemies_) e.money = rules_.startMoney;
    hasSession_ = true;
    startRound();
}

void Game::startRound() {
    ++roundNo_;
    tracers_.clear(); particles_.clear(); feed_.clear(); deathInfo_.clear(); hud_.reset();
    buyOpen_ = false; shotNoise_ = false; roundWinner_ = -1; roundReason_.clear();
    bomb_ = BombState::Carried; bombCarrier_ = -1; defuser_ = -1; plantProg_ = defuseProg_ = 0.f;
    bombWasPlanted_ = false; capture_ = 0.f; coreHp_ = rules_.coreMax; beepT_ = 0.f;

    if (playerDiedLastRound_) { player_.resetLoadout(); }
    playerDiedLastRound_ = false;
    player_.hp = 100.f;

    int slot[2] = {0, 0};
    slot[playerTeam_] = 1;
    player_.reset(playerTeam_ == kAttack ? level_.atkSpawn[0] : level_.defSpawn[0]);
    tickAcc_ = 0.f; jumpLatch_ = false;
    player_.yaw = playerTeam_ == kAttack ? 0.f : kPi;
    player_.frozen = true;
    input_.resetLatches();
    zoomT_ = 0.f; curFov_ = settings_.fov;
    for (auto& e : enemies_) {
        glm::vec3 sp = e.team == kAttack ? level_.atkSpawn[slot[kAttack]++ % 5] : level_.defSpawn[slot[kDefend]++ % 5];
        bool wasDead = !e.alive();
        e.respawn(sp, e.team == kAttack ? 0.f : kPi);
        if (wasDead) { e.armor = 0.f; e.rifle = false; e.kit = false; }
        botBuy(e);
    }
    if (mode_ == Mode::Defusal) {
        std::vector<int> c;
        if (playerTeam_ == kAttack) c.push_back(0);
        for (const auto& e : enemies_) if (e.team == kAttack) c.push_back(e.id);
        if (!c.empty()) bombCarrier_ = c[rng::rangeInt(0, (int)c.size() - 1)];
        bombSite_ = rng::rangeInt(0, 1);
    }
    roundTime_ = rules_.roundTime > 0.f ? rules_.roundTime : (mode_ == Mode::Defusal ? 115.f : (mode_ == Mode::Push ? 120.f : 150.f));
    assignGoals();
    phase_ = Phase::Freeze; phaseT_ = rules_.freezeTime;
    enterState(GameState::Playing);
}

void Game::botBuy(Enemy& e) {
    int rifleCost = e.team == kAttack ? 2700 : 3100;
    if (!e.rifle && e.money >= rifleCost) { e.money -= rifleCost; e.rifle = true; }
    if (e.armor <= 0.f && e.money >= 650 + (e.rifle ? 0 : 400)) { e.money -= 650; e.armor = 100.f; }
    if (mode_ == Mode::Defusal && e.team == kDefend && !e.kit && e.money >= 400 && rng::range(0.f, 1.f) < 0.6f) { e.money -= 400; e.kit = true; }
}

void Game::assignGoals() {
    const Zone& site = bombSite_ == 0 ? level_.siteA : level_.siteB;
    int atkIdx = 0, defIdx = 0;
    for (auto& e : enemies_) {
        e.hold = false;
        if (e.team == kAttack) {
            glm::vec3 g, look;
            if (mode_ == Mode::Defusal) {
                if (bomb_ == BombState::Planted) { g = around(bombPos_, 4.f); look = bombPos_; }
                else if (e.id == bombCarrier_) { g = site.pos; look = site.pos; }
                else if (atkIdx == 0 && settings_.enemyBots + settings_.allyBots > 4) { g = glm::vec3(0.f, 0.f, -2.f); look = glm::vec3(0.f, 0.f, -20.f); }
                else { g = around(site.pos, 3.5f); look = site.pos; }
            } else if (mode_ == Mode::Push) { g = around(level_.pushZone.pos, 3.f); look = level_.pushZone.pos; }
            else { g = level_.atkCore[atkIdx % 3] + glm::vec3(rng::range(-1.5f, 1.5f), 0.f, 0.f); look = level_.coreCenter(); }
            e.goal = g; e.hasGoal = true; e.lookYaw = yawTo(look - g);
            ++atkIdx;
        } else {
            glm::vec3 g;
            if (mode_ == Mode::Defusal) g = bomb_ == BombState::Planted ? bombPos_ : level_.holdDefuse[defIdx % 5];
            else if (mode_ == Mode::Push) g = level_.holdPush[defIdx % 5];
            else g = level_.holdCore[defIdx % 5];
            e.goal = g; e.hasGoal = true; e.lookYaw = kPi + rng::range(-0.4f, 0.4f);
            ++defIdx;
        }
    }
}

void Game::updateMatch(float dt) {
    if (mpMode_) { updateMpMatch(dt); return; }
    for (auto& k : feed_) k.life -= dt;
    feed_.erase(std::remove_if(feed_.begin(), feed_.end(), [](const KillMsg& k) { return k.life <= 0.f; }), feed_.end());
    switch (phase_) {
    case Phase::Freeze:
        phaseT_ -= dt;
        if (phaseT_ <= 0.f) {
            phase_ = Phase::Live; player_.frozen = false;
            if (buyOpen_) toggleBuy();
        }
        break;
    case Phase::Live:
        roundTime_ -= dt;
        updateBots(dt);
        updateObjectives(dt);
        break;
    case Phase::RoundEnd:
        phaseT_ -= dt;
        if (phaseT_ <= 0.f) { if (matchWinner_ >= 0) enterState(GameState::MatchOver); else startRound(); }
        break;
    }
}

void Game::updateBots(float dt) {
    std::vector<TargetInfo> tg;
    for (auto& e : enemies_) {
        if (!e.alive()) continue;
        tg.clear();
        if (e.team != playerTeam_ && player_.alive())
            tg.push_back({0, player_.pos, player_.eyePos(), player_.crouching, std::max(player_.noise, shotNoise_ ? 35.f : 0.f)});
        for (const auto& o : enemies_)
            if (o.team != e.team && o.alive()) tg.push_back({o.id, o.pos, o.eyePos(), false, o.noise()});
        EnemyEvent ev = e.update(dt, level_, nav_, tg);
        if (!ev.fired) continue;
        float dist = glm::distance(ev.from, player_.pos);
        audio_.play(Snd::EnemyShot, std::clamp(1.f - dist / 50.f, 0.1f, 1.f), rng::range(0.9f, 1.1f), panFor(ev.from));
        tracers_.push_back({ev.from, ev.to, 0.08f, true});
        if (!ev.hit) continue;
        if (ev.targetId == 0) damagePlayer(ev.damage, e.id, e.pos);
        else if (Enemy* v = botById(ev.targetId)) damageBot(*v, ev.damage, e.id, e.pos);
    }
}

void Game::damagePlayer(float dmg, int attackerId, const glm::vec3& from) {
    if (!player_.alive()) return;
    if (player_.armor > 0.f) { player_.armor = std::max(0.f, player_.armor - dmg * 0.5f); dmg *= 0.5f; }
    player_.takeDamage(dmg);
    hud_.onHurt(wrapAngle(yawTo(from - player_.pos) - player_.viewYaw()));
    audio_.play(Snd::Hurt, 0.7f);
    if (!player_.alive()) onKill(attackerId, 0);
}

bool Game::damageBot(Enemy& e, float dmg, int attackerId, const glm::vec3& from, float armorPen) {
    if (!e.alive()) return false;
    if (e.armor > 0.f) { e.armor = std::max(0.f, e.armor - dmg * (1.f - armorPen)); dmg *= armorPen; }
    bool killed = e.takeDamage(dmg, from);
    if (killed) onKill(attackerId, e.id);
    return killed;
}

void Game::dropBombIfCarrier(int victimId, const glm::vec3& at) {
    if (bomb_ == BombState::Carried && bombCarrier_ == victimId) {
        bomb_ = BombState::Dropped; bombPos_ = glm::vec3(at.x, 0.f, at.z); bombCarrier_ = -1; plantProg_ = 0.f;
    }
}

void Game::onKill(int killerId, int victimId) {
    int kt = teamOf(killerId);
    std::string line = fmt("%s [%s] %s", nameOf(killerId).c_str(), weaponNameOf(killerId).c_str(), nameOf(victimId).c_str());
    feed_.push_back({line, 6.f, kt == playerTeam_ ? 1 : 2});
    if (feed_.size() > 5) feed_.erase(feed_.begin());
    addMoney(killerId, killerId == 0 ? player_.weapon().def().killReward : 300);
    if (killerId == 0) { ++kills_; audio_.play(Snd::Headshot, 0.6f); }
    if (victimId == 0) {
        dropBombIfCarrier(0, player_.pos);
        playerDiedLastRound_ = true;
        const Enemy* k = botById(killerId);
        if (k) deathInfo_ = fmt("Killed by %s (%s), %.0f m away, %d HP left", nameOf(killerId).c_str(), weaponNameOf(killerId).c_str(),
                                glm::distance(k->pos, player_.pos), (int)std::max(0.f, k->hp));
    } else if (Enemy* v = botById(victimId)) {
        dropBombIfCarrier(victimId, v->pos);
        v->armor = 0.f; v->rifle = false; v->kit = false;
    }
}

void Game::updateObjectives(float dt) {
    for (auto& e : enemies_) e.hold = false;
    const bool pLive = player_.alive() && !buyOpen_;
    const bool pStill = player_.speed2d() < 1.0f && player_.onGround;

    if (mode_ == Mode::Defusal) {
        if (bomb_ == BombState::Dropped) {
            int pick = -1;
            if (playerTeam_ == kAttack && pLive && flatDist(player_.pos, bombPos_) < 1.4f) pick = 0;
            Enemy* nearest = nullptr; float nd = 1e9f;
            for (auto& e : enemies_)
                if (e.team == kAttack && e.alive()) {
                    float d = flatDist(e.pos, bombPos_);
                    if (d < 1.4f && pick < 0) pick = e.id;
                    if (d < nd) { nd = d; nearest = &e; }
                }
            if (nearest && nearest->goal.x != bombPos_.x) { nearest->goal = bombPos_; nearest->hasGoal = true; }
            if (pick >= 0) { bomb_ = BombState::Carried; bombCarrier_ = pick; plantProg_ = 0.f; assignGoals(); }
        }
        if (bomb_ == BombState::Carried && bombCarrier_ >= 0) {
            glm::vec3 cpos; bool ok = false, planting = false;
            if (bombCarrier_ == 0) {
                if (player_.alive()) { cpos = player_.pos; ok = true; }
            } else if (Enemy* c = botById(bombCarrier_)) {
                if (c->alive()) { cpos = c->pos; ok = true; }
            }
            if (ok) {
                bool inA = flatDist(cpos, level_.siteA.pos) < level_.siteA.radius, inB = flatDist(cpos, level_.siteB.pos) < level_.siteB.radius;
                bool inSite = inA || inB;
                if (bombCarrier_ == 0) planting = inSite && pLive && pStill && input_.use();
                else if (Enemy* c = botById(bombCarrier_)) {
                    planting = inSite && c->state != Enemy::State::Attack;
                    c->hold = planting;
                }
                if (planting) plantProg_ += dt; else plantProg_ = 0.f;
                if (plantProg_ >= rules_.plantTime) {
                    bomb_ = BombState::Planted; bombPos_ = glm::vec3(cpos.x, 0.f, cpos.z); bombTimer_ = rules_.bombTime;
                    bombSite_ = inA ? 0 : 1; bombWasPlanted_ = true;
                    addMoney(bombCarrier_, 300); bombCarrier_ = -1; plantProg_ = 0.f; beepT_ = 0.f;
                    audio_.play(Snd::Beep);
                    feed_.push_back({"The bomb has been planted!", 5.f, 0});
                    assignGoals();
                }
            }
        }
        if (bomb_ == BombState::Planted) {
            bombTimer_ -= dt;
            beepT_ -= dt;
            if (beepT_ <= 0.f) {
                audio_.play(Snd::Beep, std::clamp(1.f - glm::distance(player_.pos, bombPos_) / 45.f, 0.25f, 1.f), 1.f, panFor(bombPos_));
                beepT_ = bombTimer_ > 10.f ? 1.f : (bombTimer_ > 5.f ? 0.5f : 0.25f);
            }
            int cand = -1; bool candKit = false;
            if (playerTeam_ == kDefend && pLive && pStill && input_.use() && flatDist(player_.pos, bombPos_) < 2.3f) { cand = 0; candKit = player_.kit; }
            else for (auto& e : enemies_)
                if (e.team == kDefend && e.alive() && flatDist(e.pos, bombPos_) < 2.0f && e.state != Enemy::State::Attack) {
                    cand = e.id; candKit = e.kit; e.hold = true; break;
                }
            if (cand != defuser_) { defuser_ = cand; defuseProg_ = 0.f; }
            if (cand >= 0) {
                defuseProg_ += dt;
                if (defuseProg_ >= (candKit ? rules_.defuseKitTime : rules_.defuseTime)) {
                    bomb_ = BombState::Defused; addMoney(cand, 300);
                    endRound(kDefend, "Bomb defused");
                    return;
                }
            } else defuseProg_ = 0.f;
        }
        int atkA = aliveCount(kAttack), defA = aliveCount(kDefend);
        if (bomb_ == BombState::Planted && bombTimer_ <= 0.f) { bomb_ = BombState::Exploded; endRound(kAttack, "The bomb exploded"); }
        else if (defA == 0) endRound(kAttack, "Defenders eliminated");
        else if (atkA == 0 && bomb_ != BombState::Planted) endRound(kDefend, "Attackers eliminated");
        else if (roundTime_ <= 0.f && bomb_ != BombState::Planted) endRound(kDefend, "Time ran out");
        return;
    }

    int atkA = aliveCount(kAttack), defA = aliveCount(kDefend);
    if (mode_ == Mode::Push) {
        int a = 0, d = 0;
        const Zone& z = level_.pushZone;
        if (playerTeam_ == kAttack ? (player_.alive() && flatDist(player_.pos, z.pos) < z.radius) : false) ++a;
        if (playerTeam_ == kDefend ? (player_.alive() && flatDist(player_.pos, z.pos) < z.radius) : false) ++d;
        for (const auto& e : enemies_)
            if (e.alive() && flatDist(e.pos, z.pos) < z.radius) (e.team == kAttack ? a : d)++;
        if (a > 0 && d == 0) capture_ += 100.f / rules_.captureTime * dt;
        else if (a == 0) capture_ = std::max(0.f, capture_ - 4.f * dt);
        if (capture_ >= 100.f) endRound(kAttack, "Zone captured");
        else if (defA == 0) endRound(kAttack, "Defenders eliminated");
        else if (atkA == 0) endRound(kDefend, "Attackers eliminated");
        else if (roundTime_ <= 0.f) endRound(kDefend, "Zone held");
        return;
    }

    glm::vec3 cc = level_.coreCenter();
    for (auto& e : enemies_) {
        if (e.team != kAttack || !e.alive() || e.state == Enemy::State::Attack || e.state == Enemy::State::Chase) continue;
        float dist = glm::distance(e.eyePos(), cc);
        if (dist > 16.f) continue;
        glm::vec3 dir = (cc - e.eyePos()) / dist; float t;
        bool hit = level_.raycast(e.eyePos(), dir, dist, t);
        if (hit && t < dist - 1.8f) continue;
        e.hold = true; e.actT += dt;
        if (e.actT >= 0.5f) {
            e.actT = 0.f; coreHp_ -= 8.f;
            tracers_.push_back({e.gunPos(), cc, 0.08f, true});
            audio_.play(Snd::EnemyShot, std::clamp(1.f - glm::distance(e.pos, player_.pos) / 50.f, 0.1f, 0.8f), 1.f, panFor(e.pos));
        }
    }
    if (coreHp_ <= 0.f) endRound(kAttack, "The core was destroyed");
    else if (defA == 0) endRound(kAttack, "Defenders eliminated");
    else if (atkA == 0) endRound(kDefend, "Attackers eliminated");
    else if (roundTime_ <= 0.f) endRound(kDefend, "The core was defended");
}

void Game::endRound(int winner, const char* reason) {
    if (phase_ != Phase::Live) return;
    phase_ = Phase::RoundEnd; phaseT_ = rules_.roundEndTime;
    roundWinner_ = winner; roundReason_ = reason;
    if (winner == kAttack) ++scoreAtk_; else ++scoreDef_;
    for (int team = 0; team < 2; ++team) {
        int& streak = team == kAttack ? lossAtk_ : lossDef_;
        int reward;
        if (team == winner) { reward = this->reward(3250); streak = std::max(0, streak - 1); }
        else {
            reward = this->reward(std::min(1400 + 500 * streak, 3400));
            if (mode_ == Mode::Defusal && team == kAttack && bombWasPlanted_) reward += this->reward(800);
            ++streak;
        }
        if (team == playerTeam_) addMoney(0, reward);
        for (auto& e : enemies_) if (e.team == team) addMoney(e.id, reward);
    }
    if (scoreAtk_ >= roundsToWin_) matchWinner_ = kAttack;
    else if (scoreDef_ >= roundsToWin_) matchWinner_ = kDefend;
    player_.frozen = false;
}

void Game::spawnImpact(const glm::vec3& pos, Mat mat, const glm::vec3& shotDir) {
    glm::vec3 col = mat == Mat::Wood ? glm::vec3(196, 146, 84) : mat == Mat::Metal ? glm::vec3(255, 214, 120)
                  : mat == Mat::Plaster ? glm::vec3(232, 226, 212) : mat == Mat::Floor ? glm::vec3(160, 150, 130) : glm::vec3(196, 196, 200);
    int n = mat == Mat::Metal ? 7 : 5;
    if (settings_.quality == 0) n = std::max(2, n / 2); else if (settings_.quality == 1) n = std::max(3, n * 3 / 4);
    for (int i = 0; i < n; ++i) {
        glm::vec3 v = -shotDir * rng::range(0.8f, 3.2f) + glm::vec3(rng::range(-1.6f, 1.6f), rng::range(0.4f, 2.2f), rng::range(-1.6f, 1.6f));
        float life = mat == Mat::Metal ? rng::range(0.15f, 0.3f) : rng::range(0.3f, 0.6f);
        particles_.push_back({pos, v, col, life, life, rng::range(0.03f, mat == Mat::Metal ? 0.05f : 0.09f)});
    }
    if (particles_.size() > 400) particles_.erase(particles_.begin(), particles_.begin() + 100);
}

void Game::playerShoot(float spreadDeg) {
    const WeaponDef& d = player_.weapon().def();
    glm::vec3 dir = player_.aimDir();
    glm::vec3 right = glm::normalize(glm::cross(dir, glm::vec3(0.f, 1.f, 0.f)));
    glm::vec3 up = glm::cross(right, dir);
    float r = std::tan(glm::radians(spreadDeg)) * std::sqrt(rng::range(0.f, 1.f));
    float th = rng::range(0.f, 2.f * kPi);
    glm::vec3 shot = glm::normalize(dir + right * (r * std::cos(th)) + up * (r * std::sin(th)));
    glm::vec3 origin = player_.eyePos();

    struct EHit { float t; Enemy* e; bool head; };
    std::vector<EHit> eh;
    for (auto& e : enemies_) {
        if (e.team == playerTeam_) continue;
        float t; bool head;
        if (e.rayHit(origin, shot, d.range, t, head)) eh.push_back({t, &e, head});
    }
    std::sort(eh.begin(), eh.end(), [](const EHit& a, const EHit& b) { return a.t < b.t; });

    float floorT = shot.y < -1e-4f ? -origin.y / shot.y : 1e9f;
    float endT = std::min(d.range, floorT);
    Mat endMat = Mat::Floor;
    bool stoppedByWorld = floorT < d.range;
    float dmgMul = 1.f;
    bool wallbang = false;

    for (const auto& bh : level_.rayBoxes(origin, shot, endT)) {
        if (!eh.empty() && eh[0].t < bh.tIn) break;
        if (!mpMode_ && mode_ == Mode::Defense && playerTeam_ == kAttack && level_.isCore(bh.box)) {
            coreHp_ -= d.damage * 0.5f * dmgMul;
            hud_.onHit(false, false, wallbang); audio_.play(Snd::Hit);
            endT = bh.tIn; endMat = Mat::Metal; stoppedByWorld = true;
            break;
        }
        float pen = matPenetration(bh.box->mat);
        float thick = bh.tOut - bh.tIn;
        float retained = pen > 0.f ? std::pow(pen, thick / (0.5f * std::max(0.1f, d.penPower))) : 0.f;
        if (retained * dmgMul < 0.12f) {
            endT = bh.tIn; endMat = bh.box->mat; stoppedByWorld = true;
            break;
        }
        dmgMul *= retained; wallbang = true;
        spawnImpact(origin + shot * bh.tIn, bh.box->mat, shot);
        spawnImpact(origin + shot * bh.tOut, bh.box->mat, -shot);
    }

    glm::vec3 muzzle = origin + dir * 0.6f + right * 0.18f - up * 0.14f;
    float finalT = endT;
    if (!eh.empty() && eh[0].t < endT) {
        EHit& h = eh[0];
        float dmg = d.damage * std::pow(d.rangeMod, h.t / 12.5f) * dmgMul * (h.head ? d.headMul : 1.f);
        finalT = h.t;
        if (mpMode_) {
            h.e->hitFlash = 0.12f;
            float estDmg = h.e->armor > 0.f ? dmg * d.armorPen : dmg;
            hud_.onHit(h.head, (h.e->hp - estDmg) <= 0.f, wallbang);
            audio_.play(h.head ? Snd::Headshot : Snd::Hit);
            spawnImpact(origin + shot * h.t, Mat::Plaster, shot);
            NetEvent ev;
            ev.kind = 2;
            ev.flags = (uint8_t)((h.head ? 1 : 0) | (wallbang ? 2 : 0));
            ev.sound = (uint8_t)std::clamp(d.sound, 0, 3);
            ev.weaponIdx = (uint8_t)std::clamp(player_.current, 0, 255);
            ev.damage = dmg; ev.armorPen = d.armorPen;
            ev.fx = muzzle.x; ev.fy = muzzle.y; ev.fz = muzzle.z;
            glm::vec3 hitPt = origin + shot * finalT;
            ev.tx = hitPt.x; ev.ty = hitPt.y; ev.tz = hitPt.z;
            net_.sendEvent(ev);
        } else {
            bool killed = damageBot(*h.e, dmg, 0, player_.pos, d.armorPen);
            hud_.onHit(h.head, killed, wallbang);
            audio_.play(h.head ? Snd::Headshot : Snd::Hit);
            spawnImpact(origin + shot * h.t, Mat::Plaster, shot);
        }
    } else {
        if (stoppedByWorld) spawnImpact(origin + shot * endT, endMat, shot);
        if (mpMode_) {
            NetEvent ev;
            ev.kind = 1;
            ev.sound = (uint8_t)std::clamp(d.sound, 0, 3);
            ev.weaponIdx = (uint8_t)std::clamp(player_.current, 0, 255);
            ev.fx = muzzle.x; ev.fy = muzzle.y; ev.fz = muzzle.z;
            glm::vec3 endPt = origin + shot * finalT;
            ev.tx = endPt.x; ev.ty = endPt.y; ev.tz = endPt.z;
            net_.sendEvent(ev);
        }
    }

    tracers_.push_back({muzzle, origin + shot * finalT, 0.06f, false});
    static const Snd kSnd[] = {Snd::PistolShot, Snd::RifleShot, Snd::SniperShot, Snd::Knife};
    audio_.play(kSnd[std::clamp(d.sound, 0, 3)], 1.f, rng::range(0.95f, 1.05f));
    player_.addPunch(player_.weapon().lastRecoil());
    shotNoise_ = true;
}

void Game::meleeAttack() {
    const WeaponDef& d = player_.weapon().def();
    glm::vec3 origin = player_.eyePos(), dir = player_.aimDir();
    float wallT = d.range;
    level_.raycast(origin, dir, d.range, wallT);
    Enemy* best = nullptr; float bestT = wallT; bool bestHead = false;
    for (auto& e : enemies_) {
        if (e.team == playerTeam_) continue;
        float t; bool head;
        if (e.rayHit(origin, dir, bestT, t, head) && t < bestT) { bestT = t; best = &e; bestHead = head; }
    }
    audio_.play(Snd::Knife, 1.f, rng::range(0.9f, 1.1f));
    if (!best) {
        if (mpMode_) {
            NetEvent ev; ev.kind = 1; ev.flags = 4; ev.sound = 3;
            ev.fx = origin.x; ev.fy = origin.y; ev.fz = origin.z;
            net_.sendEvent(ev);
        }
        return;
    }
    glm::vec3 flat = glm::normalize(glm::vec3(dir.x, 0.f, dir.z));
    float dmg = d.damage * (bestHead ? d.headMul : 1.f);
    if (glm::dot(best->forward(), flat) > 0.5f) dmg *= d.backstab;
    if (mpMode_) {
        best->hitFlash = 0.12f;
        float estDmg = best->armor > 0.f ? dmg * d.armorPen : dmg;
        hud_.onHit(bestHead, (best->hp - estDmg) <= 0.f, false);
        audio_.play(Snd::Hit);
        NetEvent ev; ev.kind = 2; ev.flags = (uint8_t)((bestHead ? 1 : 0) | 4);
        ev.sound = 3; ev.weaponIdx = (uint8_t)std::clamp(player_.current, 0, 255);
        ev.damage = dmg; ev.armorPen = d.armorPen;
        ev.fx = origin.x; ev.fy = origin.y; ev.fz = origin.z;
        ev.tx = best->pos.x; ev.ty = best->pos.y + 1.2f; ev.tz = best->pos.z;
        net_.sendEvent(ev);
    } else {
        bool killed = damageBot(*best, dmg, 0, player_.pos);
        hud_.onHit(bestHead, killed, false);
        audio_.play(Snd::Hit);
    }
}

bool Game::tryBuy(int item) {
    if (phase_ != Phase::Freeze || !player_.alive()) return false;
    if (item >= 0) {
        const WeaponDef& d = defs_[item];
        if (d.price <= 0 || money_ < d.price || player_.owned[item]) return false;
        if (!mpMode_ && ((d.team == 1 && playerTeam_ != kAttack) || (d.team == 2 && playerTeam_ != kDefend))) return false;
        money_ -= d.price; player_.giveWeapon(item);
    } else if (item == -1) {
        if (money_ < 650 || player_.armor >= 100.f) return false;
        money_ -= 650; player_.armor = 100.f;
    } else {
        if (mpMode_ || money_ < 400 || player_.kit || mode_ != Mode::Defusal || playerTeam_ != kDefend) return false;
        money_ -= 400; player_.kit = true;
    }
    audio_.play(Snd::Reload);
    return true;
}

SceneInfo Game::buildScene() const {
    SceneInfo si;
    si.scopeAmt = zoomT_; si.playerTeam = playerTeam_; si.enemyColor = settings_.enemyColor; si.mode = mpMode_ ? 3 : (int)mode_;
    si.bombPlanted = !mpMode_ && bomb_ == BombState::Planted; si.bombDropped = !mpMode_ && bomb_ == BombState::Dropped; si.bombPos = bombPos_;
    si.coreFrac = coreHp_ / rules_.coreMax;
    return si;
}

HudData Game::buildHud() const {
    HudData d;
    const Weapon& w = player_.weapon();
    d.hp = std::max(0.f, player_.hp); d.dead = !player_.alive();
    d.ammo = w.ammo(); d.reserve = w.reserve(); d.weapon = w.def().name; d.melee = w.def().melee;
    d.reloading = w.reloading(); d.reloadProgress = w.reloadProgress(); d.scopeAmt = zoomT_;
    float spreadRad = glm::radians(player_.spreadDeg());
    d.spreadPx = std::tan(spreadRad) / std::tan(glm::radians(curFov_ * 0.5f)) * GetScreenHeight() * 0.5f;
    d.chSize = settings_.crossSize; d.chThick = settings_.crossThick; d.chGap = settings_.crossGap;
    d.chColor = settings_.crossColor; d.chAlpha = settings_.crossAlpha; d.chDynamic = settings_.crossDynamic;
    d.chDot = settings_.crossDot; d.chOutline = settings_.crossOutline; d.chT = settings_.crossT;
    d.armor = (int)std::ceil(player_.armor); d.money = money_; d.kit = player_.kit; d.playerAttack = playerTeam_ == kAttack;
    d.scoreAtk = scoreAtk_; d.scoreDef = scoreDef_; d.roundNo = roundNo_; d.roundsToWin = roundsToWin_; d.kills = kills_;
    d.alliesAlive = aliveCount(playerTeam_); d.alliesTotal = mpMode_ ? 1 : (1 + settings_.allyBots);
    d.enemiesAlive = aliveCount(1 - playerTeam_); d.enemiesTotal = mpMode_ ? 1 : settings_.enemyBots;
    d.timeLeft = phase_ == Phase::Freeze ? roundTime_ : std::max(0.f, roundTime_);
    static const char* kModes[] = {"BOMB DEFUSAL", "PUSH", "BASE DEFENSE"};
    if (mpMode_) {
        d.modeName = net_.connected()
            ? fmt("1v1 DUEL (%s)  |  %d ms", mpIsHost_ ? "HOST" : "CLIENT", net_.pingMs())
            : (mpIsHost_ ? "1v1 DUEL (HOST)  |  WAITING" : "1v1 DUEL (CLIENT)  |  CONNECTING");
    } else {
        d.modeName = std::string(kModes[(int)mode_]) + (playerTeam_ == kAttack ? "  |  ATTACK" : "  |  DEFENSE");
    }
    d.enemyColor = settings_.enemyColor;
    d.bombPlanted = !mpMode_ && bomb_ == BombState::Planted; d.bombTime = bombTimer_;
    d.phase = (int)phase_; d.phaseTime = phaseT_;
    d.deathInfo = deathInfo_;
    for (const auto& k : feed_) d.feed.push_back({k.text, k.kind});

    if (mpMode_) {
        if (!net_.connected()) {
            if (net_.timedOut()) {
                d.banner = "DISCONNECTED";
                d.subBanner = "Opponent disconnected  (Esc -> Leave Match)";
            } else if (mpIsHost_) {
                d.banner = "WAITING FOR OPPONENT";
                d.subBanner = fmt("UDP port %d  (playit.gg -> 127.0.0.1:%d)", settings_.mpPort, settings_.mpPort);
            } else {
                d.banner = "CONNECTING...";
                d.subBanner = fmt("Target: %s  (Esc -> Leave Match)", settings_.mpAddr.c_str());
            }
        } else if (phase_ == Phase::Freeze) {
            d.banner = fmt("%d", (int)std::ceil(std::max(0.f, phaseT_)));
            d.subBanner = "1v1 Round starts - press B to open the shop";
        } else if (phase_ == Phase::RoundEnd) {
            bool won = roundWinner_ == playerTeam_;
            d.banner = won ? "ROUND WON" : "ROUND LOST";
            d.subBanner = roundReason_ + (matchWinner_ >= 0 ? "   -   MATCH OVER" : "");
        }
        return d;
    }

    if (phase_ == Phase::Freeze) {
        d.banner = fmt("%d", (int)std::ceil(phaseT_));
        d.subBanner = "Round starts - press B to open the shop";
    } else if (phase_ == Phase::RoundEnd) {
        bool won = roundWinner_ == playerTeam_;
        d.banner = won ? "ROUND WON" : "ROUND LOST";
        d.subBanner = roundReason_ + (matchWinner_ >= 0 ? "   -   MATCH OVER" : "");
    }
    if (bomb_ == BombState::Carried && bombCarrier_ == 0 && plantProg_ > 0.f) { d.bar = plantProg_ / rules_.plantTime; d.barLabel = "PLANTING..."; }
    if (defuser_ == 0 && defuseProg_ > 0.f) { d.bar = defuseProg_ / (player_.kit ? rules_.defuseKitTime : rules_.defuseTime); d.barLabel = "DEFUSING..."; }
    if (mode_ == Mode::Push) {
        d.objFrac = capture_ / 100.f; d.objLabel = fmt("ZONE CAPTURE %d%%", (int)capture_); d.objGood = playerTeam_ == kAttack;
    } else if (mode_ == Mode::Defense) {
        d.objFrac = std::max(0.f, coreHp_) / rules_.coreMax; d.objLabel = fmt("CORE %d%%", (int)(100.f * std::max(0.f, coreHp_) / rules_.coreMax)); d.objGood = playerTeam_ == kDefend;
    }

    if (settings_.showHints && phase_ == Phase::Live && player_.alive()) {
        bool atk = playerTeam_ == kAttack;
        if (mode_ == Mode::Defusal) {
            if (bomb_ == BombState::Planted) d.hint = atk ? "Guard the bomb until it explodes" : "Get to the bomb and hold E to defuse";
            else if (atk) d.hint = bombCarrier_ == 0 ? "You carry the bomb: go to site A or B, hold E to plant"
                                 : (bomb_ == BombState::Dropped ? "The bomb was dropped - pick it up!" : "Escort the bomb carrier");
            else d.hint = "Hold the sites. Shift - walk quietly";
        } else if (mode_ == Mode::Push) d.hint = atk ? "Capture the zone: stay inside, clear defenders" : "Keep attackers out of the zone";
        else d.hint = atk ? "Destroy the core: shoot it or clear the defenders" : "Protect the core";
    }
    float sx, sy;
    auto mark = [&](const glm::vec3& p, const std::string& label, int kind, float frac) {
        if (renderer_.project(player_, p, sx, sy)) d.markers.push_back({sx, sy, label, kind, frac});
    };
    for (const auto& e : enemies_)
        if (e.team == playerTeam_ && e.alive()) mark(e.pos + glm::vec3(0.f, 2.2f, 0.f), nameOf(e.id), 0, -1.f);
    if (mode_ == Mode::Defusal) { mark(level_.siteA.pos + glm::vec3(0.f, 2.5f, 0.f), "A", 1, -1.f); mark(level_.siteB.pos + glm::vec3(0.f, 2.5f, 0.f), "B", 1, -1.f); }
    else if (mode_ == Mode::Push) mark(level_.pushZone.pos + glm::vec3(0.f, 2.5f, 0.f), "P", 1, capture_ / 100.f);
    else mark(level_.coreCenter() + glm::vec3(0.f, 2.2f, 0.f), "C", 3, std::max(0.f, coreHp_) / rules_.coreMax);
    if (bomb_ == BombState::Planted || bomb_ == BombState::Dropped) mark(bombPos_ + glm::vec3(0.f, 1.2f, 0.f), "!", 2, -1.f);
    return d;
}

// ---------------- 1v1 Мультиплеер (UDP) ----------------
NetState Game::buildLocalNetState() const {
    NetState s;
    s.x = player_.pos.x; s.y = player_.pos.y; s.z = player_.pos.z;
    s.yaw = player_.yaw; s.pitch = player_.pitch;
    s.hp = std::max(0.f, player_.hp); s.armor = player_.armor;
    bool hasRifle = !player_.weapons.empty() && player_.weapon().def().slot == 0;
    s.flags = (uint8_t)((player_.alive() ? 1 : 0) | (hasRifle ? 2 : 0) | (player_.crouching ? 4 : 0) | (player_.scoped ? 8 : 0));
    s.weaponIdx = (uint8_t)std::clamp(player_.current, 0, 255);
    s.roundNo = (uint8_t)std::clamp(roundNo_, 0, 255);
    s.phase = (uint8_t)phase_;
    s.phaseT = std::max(0.f, phaseT_);
    s.roundTime = std::max(0.f, roundTime_);
    s.scoreAtk = (uint8_t)std::clamp(scoreAtk_, 0, 255);
    s.scoreDef = (uint8_t)std::clamp(scoreDef_, 0, 255);
    s.roundWinner = roundWinner_ < 0 ? 255 : (uint8_t)roundWinner_;
    s.matchWinner = matchWinner_ < 0 ? 255 : (uint8_t)matchWinner_;
    s.roundsToWin = (uint8_t)std::clamp(roundsToWin_, 1, 20);
    s.mapId = (uint8_t)std::clamp(mapId_, 0, 255);
    s.rewardPct = (uint8_t)std::clamp((int)std::lround(rules_.rewardMul * 100.f), 10, 250);
    s.startMoney100 = (uint8_t)std::clamp(rules_.startMoney / 100, 0, 160);
    s.connected = net_.connected() ? 1 : 0;
    s.roundGen = mpIsHost_ ? mpRoundGen_ : mpLastRoundGen_;
    return s;
}

void Game::startMpHost() {
    leaveMp();
    loadMap(settings_.map);   // карту выбирает хост; клиент получит её номер в пакете состояния
    applyRules(true);
    std::string err;
    if (!net_.host((uint16_t)settings_.mpPort, err)) { mpError_ = err; return; }
    mpError_.clear(); mpMode_ = true; mpIsHost_ = true; hasSession_ = true;
    playerTeam_ = kAttack; roundsToWin_ = settings_.roundsToWin;
    scoreAtk_ = scoreDef_ = roundNo_ = kills_ = 0; matchWinner_ = -1; money_ = rules_.startMoney;
    enemies_.clear();
    enemies_.emplace_back(level_.defSpawn[2], 1.f, kDefend, 1);
    enemies_[0].respawn(level_.defSpawn[2], kPi);
    player_.resetLoadout();
    player_.reset(level_.atkSpawn[2]);
    player_.yaw = 0.f; player_.frozen = false;
    phase_ = Phase::Freeze; phaseT_ = rules_.freezeTime; roundTime_ = rules_.roundTime > 0.f ? rules_.roundTime : 120.f;
    mpRoundGen_ = mpLastRoundGen_ = 0; mpHasRemotePos_ = false; mpPrevRemoteAlive_ = true;
    enterState(GameState::Playing);
}

void Game::startMpJoin() {
    leaveMp();
    loadMap(0);   // до первого пакета хоста; затем клиент переключится на карту хоста
    applyRules(true);
    std::string err;
    if (!net_.join(settings_.mpAddr, err)) { mpError_ = err; return; }
    mpError_.clear(); mpMode_ = true; mpIsHost_ = false; hasSession_ = true;
    playerTeam_ = kDefend; roundsToWin_ = settings_.roundsToWin;
    scoreAtk_ = scoreDef_ = roundNo_ = kills_ = 0; matchWinner_ = -1; money_ = rules_.startMoney;
    enemies_.clear();
    enemies_.emplace_back(level_.atkSpawn[2], 1.f, kAttack, 1);
    enemies_[0].respawn(level_.atkSpawn[2], 0.f);
    player_.resetLoadout();
    player_.reset(level_.defSpawn[2]);
    player_.yaw = kPi; player_.frozen = false;
    phase_ = Phase::Freeze; phaseT_ = rules_.freezeTime; roundTime_ = rules_.roundTime > 0.f ? rules_.roundTime : 120.f;
    mpRoundGen_ = mpLastRoundGen_ = 0; mpHasRemotePos_ = false; mpPrevRemoteAlive_ = true;
    enterState(GameState::Playing);
}

void Game::leaveMp() {
    net_.close();
    mpMode_ = false; mpIsHost_ = false; mpHasRemotePos_ = false;
    mpRoundGen_ = mpLastRoundGen_ = 0; mpPrevRemoteAlive_ = true;
}

void Game::startMpMatch() {
    scoreAtk_ = scoreDef_ = roundNo_ = lossAtk_ = lossDef_ = kills_ = 0;
    roundsToWin_ = settings_.roundsToWin;
    matchWinner_ = -1; money_ = rules_.startMoney; playerDiedLastRound_ = true;
    player_.resetLoadout();
    startMpRound();
}

void Game::startMpRound() {
    ++roundNo_; ++mpRoundGen_;
    tracers_.clear(); particles_.clear(); feed_.clear(); deathInfo_.clear(); hud_.reset();
    buyOpen_ = false; shotNoise_ = false; roundWinner_ = -1; roundReason_.clear();
    if (playerDiedLastRound_) player_.resetLoadout();
    playerDiedLastRound_ = false; player_.hp = 100.f;
    player_.reset(level_.atkSpawn[2]);
    player_.yaw = 0.f; player_.frozen = true;
    tickAcc_ = 0.f; jumpLatch_ = false; input_.resetLatches(); zoomT_ = 0.f; curFov_ = settings_.fov;
    if (!enemies_.empty()) {
        enemies_[0].respawn(level_.defSpawn[2], kPi);
        enemies_[0].armor = 0.f;
    }
    mpRemoteTargetPos_ = level_.defSpawn[2]; mpRemoteTargetYaw_ = kPi;
    mpHasRemotePos_ = true; mpPrevRemoteAlive_ = true;
    roundTime_ = rules_.roundTime > 0.f ? rules_.roundTime : 120.f; phase_ = Phase::Freeze; phaseT_ = rules_.freezeTime;
    enterState(GameState::Playing);
    net_.sendStateNow(buildLocalNetState());
}

void Game::startMpRoundClient() {
    tracers_.clear(); particles_.clear(); feed_.clear(); deathInfo_.clear(); hud_.reset();
    buyOpen_ = false; shotNoise_ = false; roundWinner_ = -1; roundReason_.clear();
    if (playerDiedLastRound_) player_.resetLoadout();
    playerDiedLastRound_ = false; player_.hp = 100.f;
    player_.reset(level_.defSpawn[2]);
    player_.yaw = kPi; player_.frozen = true;
    tickAcc_ = 0.f; jumpLatch_ = false; input_.resetLatches(); zoomT_ = 0.f; curFov_ = settings_.fov;
    if (!enemies_.empty()) {
        enemies_[0].respawn(level_.atkSpawn[2], 0.f);
        enemies_[0].armor = 0.f;
    }
    mpRemoteTargetPos_ = level_.atkSpawn[2]; mpRemoteTargetYaw_ = 0.f;
    mpHasRemotePos_ = true; mpPrevRemoteAlive_ = true;
    phase_ = Phase::Freeze;
    if (state_ == GameState::MatchOver || state_ == GameState::MpMenu) enterState(GameState::Playing);
    net_.sendStateNow(buildLocalNetState());
}

void Game::endMpRound(int winner, const char* reason) {
    if (phase_ != Phase::Live) return;
    phase_ = Phase::RoundEnd; phaseT_ = 4.f;
    roundWinner_ = winner; roundReason_ = reason;
    if (winner == kAttack) ++scoreAtk_; else ++scoreDef_;
    addMoney(0, reward(winner == playerTeam_ ? 3250 : 2200));
    if (scoreAtk_ >= roundsToWin_) matchWinner_ = kAttack;
    else if (scoreDef_ >= roundsToWin_) matchWinner_ = kDefend;
    player_.frozen = false;
    net_.sendStateNow(buildLocalNetState());
}

void Game::damagePlayerMp(float dmg, float armorPen, const glm::vec3& from, int weaponIdx) {
    if (!player_.alive()) return;
    if (player_.armor > 0.f) {
        player_.armor = std::max(0.f, player_.armor - dmg * (1.f - armorPen));
        dmg *= armorPen;
    }
    player_.takeDamage(dmg);
    hud_.onHurt(wrapAngle(yawTo(from - player_.pos) - player_.viewYaw()));
    audio_.play(Snd::Hurt, 0.7f);
    if (!player_.alive()) {
        playerDiedLastRound_ = true;
        std::string wname = (weaponIdx >= 0 && weaponIdx < (int)defs_.size()) ? defs_[weaponIdx].name : "Gun";
        deathInfo_ = fmt("Killed by Opponent (%s), %.0f m away", wname.c_str(), glm::distance(from, player_.pos));
        feed_.push_back({fmt("Opponent [%s] You", wname.c_str()), 6.f, 2});
        if (feed_.size() > 5) feed_.erase(feed_.begin());
    }
    net_.sendStateNow(buildLocalNetState());
}

void Game::applyRemoteEvent(const NetEvent& ev) {
    if (ev.kind == 3) {
        if (mpIsHost_ && (state_ == GameState::MatchOver || matchWinner_ >= 0)) startMpMatch();
        return;
    }
    if (ev.kind != 1 && ev.kind != 2) return;
    glm::vec3 from(ev.fx, ev.fy, ev.fz), to(ev.tx, ev.ty, ev.tz);
    if (!enemies_.empty()) enemies_[0].flash = 0.06f;
    bool isMelee = (ev.flags & 4) != 0;
    if (!isMelee) tracers_.push_back({from, to, 0.08f, true});
    float dist = glm::distance(from, player_.pos);
    static const Snd kSnd[] = {Snd::PistolShot, Snd::RifleShot, Snd::SniperShot, Snd::Knife};
    audio_.play(kSnd[std::clamp((int)ev.sound, 0, 3)], std::clamp(1.f - dist / 55.f, 0.12f, 1.f),
                rng::range(0.95f, 1.05f), panFor(from));
    if (ev.kind == 2 && phase_ == Phase::Live && player_.alive())
        damagePlayerMp(ev.damage, ev.armorPen, from, (int)ev.weaponIdx);
}

void Game::updateMpNetwork(float dt) {
    std::vector<NetEvent> events;
    net_.poll(dt, buildLocalNetState(), events);

    if (net_.consumeJustConnected()) {
        if (mpIsHost_) startMpMatch();
    }

    if (net_.connected() && !enemies_.empty()) {
        const NetState& rs = net_.remoteState();
        Enemy& rem = enemies_[0];
        mpRemoteTargetPos_ = {rs.x, rs.y, rs.z};
        mpRemoteTargetYaw_ = rs.yaw;
        mpHasRemotePos_ = true;

        bool synced = rs.roundGen == (mpIsHost_ ? mpRoundGen_ : mpLastRoundGen_);
        if (synced) {
            rem.hp = rs.hp;
            rem.armor = rs.armor;
            rem.rifle = (rs.flags & 2) != 0;
            bool remAlive = (rs.flags & 1) != 0;
            rem.state = remAlive ? Enemy::State::Idle : Enemy::State::Dead;
            if (mpPrevRemoteAlive_ && !remAlive && phase_ == Phase::Live) {
                ++kills_;
                addMoney(0, player_.weapon().def().killReward);
                feed_.push_back({fmt("You [%s] Opponent", player_.weapon().def().name.c_str()), 6.f, 1});
                if (feed_.size() > 5) feed_.erase(feed_.begin());
                audio_.play(Snd::Headshot, 0.6f);
            }
            mpPrevRemoteAlive_ = remAlive;
        }

        if (!mpIsHost_) {
            if (rs.mapId != mapId_ && rs.mapId < Level::kMapCount) loadMap(rs.mapId);   // карта хоста
            rules_.rewardMul = std::clamp((int)rs.rewardPct, 10, 250) / 100.f;
            rules_.startMoney = std::clamp((int)rs.startMoney100, 8, 160) * 100;
            roundsToWin_ = std::clamp((int)rs.roundsToWin, 1, 20);
            scoreAtk_ = rs.scoreAtk;
            scoreDef_ = rs.scoreDef;
            roundTime_ = rs.roundTime;
            phaseT_ = rs.phaseT;
            matchWinner_ = (rs.matchWinner == 255) ? -1 : (int)rs.matchWinner;

            if (rs.roundGen != 0 && rs.roundGen != mpLastRoundGen_) {
                bool newMatch = (rs.roundNo == 1 && rs.scoreAtk == 0 && rs.scoreDef == 0);
                mpLastRoundGen_ = rs.roundGen;
                roundNo_ = rs.roundNo;
                if (newMatch) {
                    kills_ = 0; money_ = rules_.startMoney; lossAtk_ = lossDef_ = 0;
                    playerDiedLastRound_ = true; player_.resetLoadout();
                }
                startMpRoundClient();
            }

            Phase hostPhase = (Phase)std::clamp((int)rs.phase, 0, 2);
            if (phase_ == Phase::Freeze && hostPhase == Phase::Live) {
                player_.frozen = false;
                if (buyOpen_) toggleBuy();
            } else if (phase_ != Phase::RoundEnd && hostPhase == Phase::RoundEnd) {
                roundWinner_ = (rs.roundWinner == 255) ? -1 : (int)rs.roundWinner;
                roundReason_ = (roundWinner_ == kAttack) ? "Attackers won" : "Defenders won";
                addMoney(0, reward(roundWinner_ == playerTeam_ ? 3250 : 2200));
                player_.frozen = false;
            }
            phase_ = hostPhase;
            if (matchWinner_ >= 0 && phase_ == Phase::RoundEnd && phaseT_ <= 0.1f && state_ == GameState::Playing)
                enterState(GameState::MatchOver);
        }
    }

    if (!enemies_.empty()) {
        Enemy& rem = enemies_[0];
        rem.hitFlash = std::max(0.f, rem.hitFlash - dt);
        rem.flash = std::max(0.f, rem.flash - dt);
        if (mpHasRemotePos_) {
            if (glm::distance(rem.pos, mpRemoteTargetPos_) > 4.f) rem.pos = mpRemoteTargetPos_;
            else rem.pos += (mpRemoteTargetPos_ - rem.pos) * std::min(1.f, 22.f * dt);
            rem.yaw += wrapAngle(mpRemoteTargetYaw_ - rem.yaw) * std::min(1.f, 22.f * dt);
        }
    }

    for (const auto& ev : events) applyRemoteEvent(ev);
}

void Game::updateMpMatch(float dt) {
    for (auto& k : feed_) k.life -= dt;
    feed_.erase(std::remove_if(feed_.begin(), feed_.end(), [](const KillMsg& k) { return k.life <= 0.f; }), feed_.end());
    if (!net_.connected() || !mpIsHost_) return;

    switch (phase_) {
    case Phase::Freeze:
        phaseT_ -= dt;
        if (phaseT_ <= 0.f) {
            phase_ = Phase::Live; player_.frozen = false;
            if (buyOpen_) toggleBuy();
            net_.sendStateNow(buildLocalNetState());
        }
        break;
    case Phase::Live: {
        roundTime_ -= dt;
        bool remoteSynced = (net_.remoteState().roundGen == mpRoundGen_);
        bool remoteDead = remoteSynced && !enemies_.empty() && !enemies_[0].alive();
        if (!player_.alive()) endMpRound(kDefend, "Host eliminated");
        else if (remoteDead) endMpRound(kAttack, "Opponent eliminated");
        else if (roundTime_ <= 0.f) endMpRound(kDefend, "Time ran out");
        break;
    }
    case Phase::RoundEnd:
        phaseT_ -= dt;
        if (phaseT_ <= 0.f) {
            if (matchWinner_ >= 0) enterState(GameState::MatchOver);
            else startMpRound();
        }
        break;
    }
}