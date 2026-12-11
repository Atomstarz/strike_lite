#include "Game/Game.h"
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <functional>
#include "raylib.h"
#include "Math/Rng.h"
#include "Engine/Log.h"
#include "Platform/Platform.h"
#include "UI/Theme.h"
#include "version.h"

namespace {
std::string SettingsPath() { return platform::ConfigFile("settings.cfg"); }
template <class... A> std::string fmt(const char* f, A... a) { char b[128]; std::snprintf(b, sizeof b, f, a...); return b; }

using Act = std::function<void(int, bool)>;
struct Row { std::string text; Act act; };

Act istep(int& v, int lo, int hi, int st, bool cyc) {
    return [&v, lo, hi, st, cyc](int dir, bool wrap) {
        int n = v + dir * st;
        if (n > hi) n = (wrap || cyc) ? lo : hi;
        if (n < lo) n = cyc ? hi : lo;
        v = n;
    };
}
// Переключение по списку допустимых значений (ближайшее к текущему + шаг по кругу)
Act lstep(int& v, std::vector<int> list) {
    return [&v, list](int dir, bool) {
        int idx = 0, best = 1 << 30;
        for (int i = 0; i < (int)list.size(); ++i) { int d = std::abs(list[i] - v); if (d < best) { best = d; idx = i; } }
        v = list[(idx + dir + (int)list.size()) % (int)list.size()];
    };
}
const std::vector<int> kRoundsList = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 15};
const char* kModeName[] = {"Bomb Defusal", "Push", "Base Defense"};
const char* kModeDesc[] = {
    "Attackers plant the bomb at A or B, defenders stop them or defuse it",
    "Attackers capture the zone, defenders hold it",
    "Attackers destroy the core, defenders protect it"
};
const char* kDiffName[] = {"Easy", "Normal", "Hard"};
}

Game::Game()
    : settings_(Settings::load(SettingsPath())),
      window_("Strike Lite", settings_.resW, settings_.resH, settings_.displayMode, settings_.msaa, settings_.vsync),
      audio_(settings_.volume),
      nav_(level_) {
    mainMenu_.items  = {"Play", "Multiplayer 1v1", "Options", "Quit"};
    pauseMenu_.items = {"Resume", "Options", "Leave Match", "Quit"};
    overMenu_.items  = {"Rematch", "Main Menu", "Quit"};
    optionsMenu_.items = {"Back"};
    window_.setMaxFps(settings_.maxFps);
    window_.setVsync(settings_.vsync);
    input_.setBindings(settings_.keys);
    player_.setMovementConfig(mv::MovementConfig::LoadOrCreate(platform::ConfigFile("movement.cfg")));
    defs_ = WeaponDef::loadAll(platform::ConfigFile("weapons.cfg"));
    player_.setLoadout(defs_);
    renderer_.loadWeapons(defs_);
    ui::Init();
    curFov_ = settings_.fov;
}

Game::~Game() {
    net_.close();
    ui::Shutdown();
    input_.setCaptured(false);
    settings_.displayMode = window_.displayMode();
    settings_.fullscreen = window_.isFullscreen();
    settings_.save(SettingsPath());
}

void Game::run() {
    while (!window_.shouldClose() && !quit_) {
        float dt = std::min(GetFrameTime(), 0.05f);
        double t0 = Profiler::NowMs();
        update(dt);
        double t1 = Profiler::NowMs();
        draw();
        double t2 = Profiler::NowMs();
        if (prof_.Record(GetFrameTime() * 1000.0, t1 - t0, t2 - t1) && state_ == GameState::Playing)
            Log::Write("INFO", "%s", prof_.Format(prof_.last(), platform::Get().ResidentMemoryKB()).c_str());
    }
    Log::Write("INFO", "%s", prof_.Overall().c_str());
}

void Game::enterState(GameState s) {
    state_ = s;
    input_.setCaptured(s == GameState::Playing && !buyOpen_);
    mainMenu_.selected = setupMenu_.selected = mpMenu_.selected = rulesMenu_.selected = pauseMenu_.selected = optionsMenu_.selected = overMenu_.selected = 0;
}

void Game::openOptions(GameState from) {
    optionsReturn_ = from;
    optionsUI_.open(settings_);
    enterState(GameState::Options);
}

void Game::toggleBuy() {
    buyOpen_ = !buyOpen_;
    input_.setCaptured(!buyOpen_);
    buyMenu_.selected = 0;
}

void Game::update(float dt) {
    if (IsKeyPressed(KEY_ENTER) && (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT))) {
        window_.toggleFullscreen();
        settings_.displayMode = window_.displayMode();
        settings_.fullscreen = window_.isFullscreen();
        if (state_ == GameState::Options) optionsUI_.syncDisplay(settings_);
        return;
    }
    if (IsKeyPressed(KEY_F3)) showPerf_ = !showPerf_;
    input_.setToggles(settings_.toggleAim, settings_.toggleCrouch);
    input_.update();
    if (mpMode_) updateMpNetwork(dt);

    switch (state_) {
    case GameState::MainMenu: {
        int r = mainMenu_.update();
        if (r == 0) enterState(GameState::Setup);
        else if (r == 1) { mpError_.clear(); mpEditing_ = false; enterState(GameState::MpMenu); }
        else if (r == 2) openOptions(GameState::MainMenu);
        else if (r == 3) quit_ = true;
        break;
    }
    case GameState::Setup: updateSetup(); break;
    case GameState::MpMenu: updateMpMenu(); break;
    case GameState::Rules: updateRules(); break;
    case GameState::Playing: updatePlaying(dt); break;
    case GameState::Paused: {
        if (input_.escPressed()) { enterState(GameState::Playing); break; }
        int r = pauseMenu_.update();
        if (r == 0) enterState(GameState::Playing);
        else if (r == 1) openOptions(GameState::Paused);
        else if (r == 2) { leaveMp(); hasSession_ = false; enterState(GameState::MainMenu); }
        else if (r == 3) quit_ = true;
        break;
    }
    case GameState::Options: updateOptions(); break;
    case GameState::MatchOver: {
        int r = overMenu_.update();
        if (r == 0) {
            if (mpMode_) {
                if (mpIsHost_) startMpMatch();
                else { NetEvent ev; ev.kind = 3; net_.sendEvent(ev); }
            } else {
                startMatch();
            }
        }
        else if (r == 1) { leaveMp(); hasSession_ = false; enterState(GameState::MainMenu); }
        else if (r == 2) quit_ = true;
        break;
    }
    }
}

// ---------------- Настройка матча ----------------
void Game::updateSetup() {
    std::vector<Row> rows;
    bool back = false;
    rows.push_back({fmt("Mode: %s", kModeName[settings_.mode]), istep(settings_.mode, 0, 2, 1, true)});
    settings_.map = std::clamp(settings_.map, 0, Level::kMapCount - 1);
    rows.push_back({fmt("Map: %s", Level::mapName(settings_.map)), istep(settings_.map, 0, Level::kMapCount - 1, 1, true)});
    rows.push_back({std::string("Your side: ") + (settings_.side == 0 ? "Attackers" : "Defenders"), istep(settings_.side, 0, 1, 1, true)});
    rows.push_back({fmt("Enemy bots: %d", settings_.enemyBots), istep(settings_.enemyBots, 2, 5, 1, true)});
    rows.push_back({fmt("Allied bots: %d  (team of %d)", settings_.allyBots, settings_.allyBots + 1), istep(settings_.allyBots, 0, 4, 1, true)});
    rows.push_back({fmt("First to %d rounds", settings_.roundsToWin), lstep(settings_.roundsToWin, kRoundsList)});
    rows.push_back({fmt("Difficulty: %s", kDiffName[settings_.difficulty]), istep(settings_.difficulty, 0, 2, 1, true)});
    rows.push_back({"Match rules  >", [this](int, bool wrap) { if (wrap) { settings_.save(SettingsPath()); rulesReturn_ = GameState::Setup; enterState(GameState::Rules); } }});
    rows.push_back({"START MATCH", [this](int, bool wrap) { if (wrap) { settings_.save(SettingsPath()); startMatch(); } }});
    rows.push_back({"Back", [&back](int, bool wrap) { if (wrap) back = true; }});
    setupMenu_.items.clear();
    for (auto& r : rows) setupMenu_.items.push_back(r.text);

    if (IsKeyPressed(KEY_ESCAPE)) back = true;
    int sel = std::clamp(setupMenu_.selected, 0, (int)rows.size() - 1);
    if (IsKeyPressed(KEY_RIGHT) && sel < 7) rows[sel].act(+1, false);
    if (IsKeyPressed(KEY_LEFT) && sel < 7) rows[sel].act(-1, false);
    int r = setupMenu_.update();
    if (r >= 0 && r < (int)rows.size()) rows[r].act(+1, true);
    if (back && state_ == GameState::Setup) { settings_.save(SettingsPath()); enterState(GameState::MainMenu); }
}

// ---------------- Правила матча ----------------
void Game::updateRules() {
    Settings& c = settings_;
    std::vector<Row> rows;
    std::vector<std::string> desc;
    auto add = [&](std::string text, Act act, const char* d) { rows.push_back({std::move(text), std::move(act)}); desc.push_back(d); };
    auto sec = [](int v) { return v == 0 ? std::string("Auto") : std::to_string(v) + " s"; };

    add("Round time: " + sec(c.ruleRoundTime), lstep(c.ruleRoundTime, {0, 45, 60, 75, 90, 105, 115, 120, 150, 180, 240, 300}),
        "Auto = by mode (Defusal 115 s, Push 120 s, Defense 150 s, 1v1 120 s)");
    add("Freeze time: " + sec(c.ruleFreeze), lstep(c.ruleFreeze, {0, 3, 5, 8, 10, 15, 20, 30}),
        "Buy phase before each round. Auto = 10 s vs bots, 6 s in 1v1");
    add(c.ruleStartMoney == 0 ? std::string("Start money: Auto") : fmt("Start money: $%d", c.ruleStartMoney),
        lstep(c.ruleStartMoney, {0, 800, 1600, 2400, 3500, 5000, 8000, 16000}), "Auto = $800 vs bots, $3500 in 1v1");
    add(fmt("Round rewards: %d%%", c.ruleRewardPct), lstep(c.ruleRewardPct, {25, 50, 75, 100, 125, 150, 200, 250}),
        "Money for winning or losing a round (100% = default)");
    add(fmt("Bomb timer: %d s", c.ruleBombTime), lstep(c.ruleBombTime, {25, 30, 35, 40, 45, 50, 60}), "Defusal vs bots: time from plant to explosion");
    add(fmt("Plant time: %d s", c.rulePlantTime), lstep(c.rulePlantTime, {1, 2, 3, 4, 5, 6, 8}), "Defusal vs bots: how long planting takes");
    add(fmt("Defuse time: %d s", c.ruleDefuseTime), lstep(c.ruleDefuseTime, {2, 3, 4, 5, 6, 8, 10, 12}), "Defusal vs bots: with a kit it takes 60% of this");
    add(fmt("Zone capture: %d s", c.ruleCaptureTime), lstep(c.ruleCaptureTime, {6, 8, 10, 14, 18, 24, 30, 40}), "Push vs bots: uncontested capture time");
    add(fmt("Core HP: %d", c.ruleCoreHp), lstep(c.ruleCoreHp, {200, 300, 400, 600, 800, 1000, 1500, 2000}), "Base Defense vs bots: core durability");
    const int kAdjustable = (int)rows.size();
    add("Reset to defaults", [&c](int, bool w) {
        if (!w) return;
        c.ruleRoundTime = c.ruleFreeze = c.ruleStartMoney = 0; c.ruleRewardPct = 100;
        c.ruleBombTime = 40; c.rulePlantTime = 3; c.ruleDefuseTime = 5; c.ruleCaptureTime = 14; c.ruleCoreHp = 600;
    }, "Restore every rule above to its original value");
    bool back = false;
    add("Back", [&back](int, bool w) { if (w) back = true; }, "Round time, freeze, money, rewards and rounds also apply to your 1v1 host");

    rulesMenu_.items.clear();
    for (auto& r : rows) rulesMenu_.items.push_back(r.text);
    int sel = std::clamp(rulesMenu_.selected, 0, (int)rows.size() - 1);
    rulesDesc_ = desc[sel];

    if (IsKeyPressed(KEY_ESCAPE)) back = true;
    if (IsKeyPressed(KEY_RIGHT) && sel < kAdjustable) rows[sel].act(+1, false);
    if (IsKeyPressed(KEY_LEFT) && sel < kAdjustable) rows[sel].act(-1, false);
    int r = rulesMenu_.update();
    if (r >= 0 && r < (int)rows.size()) rows[r].act(+1, true);
    if (back && state_ == GameState::Rules) { settings_.save(SettingsPath()); enterState(rulesReturn_); }
}

// ---------------- Меню 1v1 мультиплеера (UDP / playit.gg) ----------------
void Game::updateMpMenu() {
    std::vector<Row> rows;
    bool back = false;
    rows.push_back({"HOST 1v1  (Start Server)", [this](int, bool w) { if (w) { settings_.save(SettingsPath()); startMpHost(); } }});
    rows.push_back({fmt("Host UDP port: %d", settings_.mpPort), [this](int dir, bool) {
        static const int ports[] = {27015, 27016, 7777, 25565};
        int i = 0; for (int k = 0; k < 4; ++k) if (ports[k] == settings_.mpPort) i = k;
        settings_.mpPort = ports[(i + dir + 4) % 4];
    }});
    std::string addrRow = "Join address: " + settings_.mpAddr + (mpEditing_ ? "_" : "");
    rows.push_back({addrRow, [this](int, bool w) {
        if (w) { mpEditing_ = true; mpError_.clear(); while (GetCharPressed() > 0) {} }
    }});
    rows.push_back({"JOIN 1v1  (Connect)", [this](int, bool w) { if (w) { settings_.save(SettingsPath()); startMpJoin(); } }});
    rows.push_back({fmt("First to %d rounds", settings_.roundsToWin), lstep(settings_.roundsToWin, kRoundsList)});
    settings_.map = std::clamp(settings_.map, 0, Level::kMapCount - 1);
    rows.push_back({fmt("Map (host picks): %s", Level::mapName(settings_.map)), istep(settings_.map, 0, Level::kMapCount - 1, 1, true)});
    rows.push_back({"Match rules  >", [this](int, bool wrap) { if (wrap) { settings_.save(SettingsPath()); rulesReturn_ = GameState::MpMenu; enterState(GameState::Rules); } }});
    rows.push_back({"Back", [&back](int, bool w) { if (w) back = true; }});
    mpMenu_.items.clear();
    for (auto& r : rows) mpMenu_.items.push_back(r.text);

    if (mpEditing_) {
        mpMenu_.selected = 2;
        if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V)) {
            if (const char* clip = GetClipboardText()) {
                std::string s;
                for (const char* p = clip; *p && s.size() < 96; ++p)
                    if (*p >= 33 && *p <= 126) s.push_back(*p);
                if (!s.empty()) settings_.mpAddr = s;
            }
        }
        int ch = 0;
        while ((ch = GetCharPressed()) > 0)
            if (ch >= 33 && ch <= 126 && settings_.mpAddr.size() < 96) settings_.mpAddr.push_back((char)ch);
        if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !settings_.mpAddr.empty())
            settings_.mpAddr.pop_back();
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_ESCAPE)) {
            mpEditing_ = false;
            settings_.save(SettingsPath());
        }
        return;
    }

    if (IsKeyPressed(KEY_ESCAPE)) back = true;
    int sel = std::clamp(mpMenu_.selected, 0, (int)rows.size() - 1);
    if (IsKeyPressed(KEY_RIGHT) && (sel == 1 || sel == 4 || sel == 5)) rows[sel].act(+1, false);
    if (IsKeyPressed(KEY_LEFT) && (sel == 1 || sel == 4 || sel == 5)) rows[sel].act(-1, false);
    int r = mpMenu_.update();
    if (r >= 0 && r < (int)rows.size()) rows[r].act(+1, true);
    if (back && state_ == GameState::MpMenu) { settings_.save(SettingsPath()); enterState(GameState::MainMenu); }
}

// ---------------- Магазин ----------------
void Game::updateBuy() {
    std::vector<Row> rows;
    const bool atk = playerTeam_ == kAttack;
    for (int i = 0; i < (int)defs_.size(); ++i) {
        const WeaponDef& d = defs_[i];
        if (d.price <= 0 || (!mpMode_ && ((d.team == 1 && !atk) || (d.team == 2 && atk)))) continue;
        std::string t = fmt("%s   $%d", d.name.c_str(), d.price);
        if (player_.owned[i]) t += "   [owned]";
        else if (money_ < d.price) t += "   (not enough)";
        rows.push_back({t, [this, i](int, bool w) { if (w) tryBuy(i); }});
    }
    rows.push_back({fmt("Armor   $650%s", player_.armor >= 100.f ? "   [owned]" : ""), [this](int, bool w) { if (w) tryBuy(-1); }});
    if (!mpMode_ && mode_ == Mode::Defusal && !atk)
        rows.push_back({fmt("Defuse kit   $400%s", player_.kit ? "   [owned]" : ""), [this](int, bool w) { if (w) tryBuy(-2); }});
    rows.push_back({"Close", [this](int, bool w) { if (w) toggleBuy(); }});
    buyMenu_.items.clear();
    for (auto& r : rows) buyMenu_.items.push_back(r.text);
    int r = buyMenu_.update();
    if (r >= 0 && r < (int)rows.size()) rows[r].act(+1, true);
}

// ---------------- Настройки (CS2 OptionsUI) ----------------
void Game::updateOptions() {
    if (optionsUI_.update(settings_, window_, audio_, input_)) {
        settings_.displayMode = window_.displayMode();
        settings_.fullscreen = window_.isFullscreen();
        if (!player_.scoped) curFov_ = settings_.fov;
        settings_.save(SettingsPath());
        enterState(optionsReturn_);
    }
}

mv::InputState Game::makeMoveInput() const {
    mv::InputState is;
    glm::vec2 m = input_.move();
    is.forward = m.y > 0.5f; is.back = m.y < -0.5f; is.right = m.x > 0.5f; is.left = m.x < -0.5f;
    is.jumpHeld = input_.jump(); is.jumpPressed = jumpLatch_;
    is.crouchHeld = input_.crouch(); is.walkHeld = input_.quiet();
    is.attack1Held = input_.fireHeld(); is.attack2Held = input_.aimHeld();
    return is;
}

// ---------------- Игровой кадр ----------------
void Game::updatePlaying(float dt) {
    if (input_.escPressed()) {
        if (buyOpen_) toggleBuy();
        else { enterState(GameState::Paused); return; }
    }
    int steps = (!mpMode_ && !player_.alive() && phase_ == Phase::Live && IsKeyDown(KEY_SPACE)) ? 4 : 1;
    for (int i = 0; i < steps && state_ == GameState::Playing; ++i) stepPlaying(dt);
}

void Game::stepPlaying(float dt) {
    shotNoise_ = false;
    if (input_.buyPressed() && phase_ == Phase::Freeze && player_.alive() && (!mpMode_ || net_.connected())) toggleBuy();

    if (buyOpen_) updateBuy();
    else {
        int prevCur = player_.current;
        int slot = input_.weaponSlot();
        if (slot >= 1 && slot <= 3) { player_.selectSlot(slot - 1); input_.resetLatches(); }
        if (input_.nextWeapon()) { player_.nextOwned(); input_.resetLatches(); }
        if (player_.current != prevCur && !player_.weapons.empty() && player_.weapon().def().melee)
            audio_.play(Snd::Knife, 0.30f, 1.55f);

        const WeaponDef& cd = player_.weapon().def();
        bool scopedNow = cd.zoomFov > 0.f && input_.aimHeld() && !player_.weapon().reloading() && player_.alive();
        player_.scoped = scopedNow;
        if (cd.zoomFov > 0.f) {
            zoomT_ += ((scopedNow ? 1.f : 0.f) - zoomT_) * std::min(1.f, 14.f * dt);
            curFov_ = settings_.fov + (cd.zoomFov - settings_.fov) * zoomT_;
        } else { zoomT_ = 0.f; curFov_ = settings_.fov; }

        float csDeg = settings_.sensitivity * 0.022f * ((1.f - zoomT_) + zoomT_ * (curFov_ / settings_.fov) * settings_.zoomSens);
        player_.updateView(input_, dt, csDeg, settings_.invertY);
        jumpLatch_ |= input_.jumpPressed();
        tickAcc_ += dt;
        const float tickDt = player_.tickDt();
        while (tickAcc_ >= tickDt) {
            player_.tick(makeMoveInput(), level_);
            jumpLatch_ = false;
            tickAcc_ -= tickDt;
        }

        if (player_.alive()) {
            if (input_.reloadPressed()) {
                if (player_.weapon().def().melee) { player_.weapon().startTrickSpin(); audio_.play(Snd::Knife, 0.30f, 1.48f); }
                else if (player_.weapon().startReload()) audio_.play(Snd::Reload);
            }
            if (input_.inspectPressed()) {
                player_.weapon().startInspect();
                if (player_.weapon().def().melee) audio_.play(Snd::Knife, 0.24f, 1.52f);
            }
            bool want = player_.weapon().def().automatic ? input_.fireHeld() : input_.firePressed();
            if (want && phase_ == Phase::Live) {
                float spread = player_.spreadDeg();
                if (player_.weapon().fire()) {
                    if (player_.weapon().def().melee) meleeAttack(); else playerShoot(spread);
                } else if (player_.weapon().ammo() == 0) {
                    if (player_.weapon().startReload()) audio_.play(Snd::Reload);
                    else if (input_.firePressed()) audio_.play(Snd::Click);
                }
            }
        }
    }

    updateMatch(dt);
    for (auto& pt : particles_) { pt.pos = pt.pos + pt.vel * dt; pt.vel.y -= 9.f * dt; pt.life -= dt; }
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [](const Particle& q) { return q.life <= 0.f; }), particles_.end());
    for (auto& t : tracers_) t.life -= dt;
    tracers_.erase(std::remove_if(tracers_.begin(), tracers_.end(), [](const Tracer& t) { return t.life <= 0.f; }), tracers_.end());
    hud_.update(dt);
}

// ---------------- Отрисовка ----------------
void Game::draw() {
    renderer_.setFov(state_ == GameState::Playing ? curFov_ : settings_.fov);
    renderer_.setQuality(settings_.quality);
    BeginDrawing();
    ClearBackground(Color{135, 170, 210, 255});
    const int W = GetScreenWidth(), H = GetScreenHeight();

    bool scene = hasSession_ && (state_ == GameState::Playing || state_ == GameState::Paused || state_ == GameState::MatchOver ||
                                 (state_ == GameState::Options && optionsReturn_ == GameState::Paused));
    if (scene) {
        renderer_.drawWorld(player_, level_, enemies_, tracers_, particles_, buildScene());
        if (state_ == GameState::Playing) hud_.draw(buildHud());
    } else {
        DrawRectangleGradientV(0, 0, W, H, Color{14, 18, 30, 255}, Color{52, 38, 26, 255});
        double tt = GetTime();
        for (int i = 0; i < 5; ++i) {
            float ph = (float)(tt * 0.12 + i * 1.7);
            float cx = W * (0.15f + 0.18f * i) + std::sin(ph) * W * 0.03f, cy = H * (0.25f + 0.12f * (i % 3)) + std::cos(ph * 1.3f) * H * 0.03f;
            DrawCircleGradient((int)cx, (int)cy, H * (0.10f + 0.03f * (i % 2)), Color{245, 160, 40, 26}, Color{245, 160, 40, 0});
        }
    }

    switch (state_) {
    case GameState::MainMenu:
        mainMenu_.draw("STRIKE LITE", "Tactical 5v5 vs bots & 1v1 UDP");
        ui::Draw("v" STRIKE_VERSION "  (" STRIKE_GIT_HASH ")", 12, H - 24, 18, Fade(WHITE, 0.5f));
        break;
    case GameState::Setup:
        setupMenu_.draw("MATCH SETUP", kModeDesc[settings_.mode]);
        break;
    case GameState::Rules:
        rulesMenu_.draw("MATCH RULES", rulesDesc_);
        break;
    case GameState::MpMenu: {
        std::string sub = mpEditing_
            ? "Type host:port or press Ctrl+V to paste, Enter to confirm"
            : (mpError_.empty() ? "Play 1v1 over LAN or playit.gg UDP tunnel" : ("Error: " + mpError_));
        mpMenu_.draw("MULTIPLAYER 1v1", sub);
        break;
    }
    case GameState::Playing:
        if (buyOpen_) {
            DrawRectangle(0, 0, W, H, Fade(BLACK, 0.5f));
            buyMenu_.draw("SHOP", fmt("Money: $%d      Round starts in %d s", money_, (int)std::ceil(std::max(0.f, phaseT_))));
        }
        break;
    case GameState::Paused:
        DrawRectangle(0, 0, W, H, Fade(BLACK, 0.55f));
        pauseMenu_.draw("PAUSED");
        break;
    case GameState::Options: {
        if (scene) DrawRectangle(0, 0, W, H, Fade(BLACK, 0.62f));
        HudData pd = buildHud();
        pd.spreadPx = 0.f;
        optionsUI_.draw(settings_, hud_, pd);
        break;
    }
    case GameState::MatchOver: {
        bool won = matchWinner_ == playerTeam_;
        DrawRectangle(0, 0, W, H, Fade(won ? Color{0, 50, 10, 255} : Color{60, 0, 0, 255}, 0.7f));
        overMenu_.draw(won ? "VICTORY" : "DEFEAT", fmt("Score  ATK %d : %d DEF   |   Your kills: %d", scoreAtk_, scoreDef_, kills_));
        break;
    }
    }
    if (showPerf_) {
        const Profiler::Stats& st = prof_.last();
        DrawRectangle(8, 8, 520, 66, Fade(BLACK, 0.6f));
        ui::Draw(TextFormat("%d FPS   frame avg %.2f  p99 %.2f ms", GetFPS(), st.frameAvg, st.frameP99), 14, 14, 18, WHITE);
        ui::Draw(TextFormat("update %.3f ms   draw %.3f ms   RAM %.0f MB   verts %ld", st.updateAvg, st.drawAvg,
                            platform::Get().ResidentMemoryKB() / 1024.0, renderer_.vertsLastFrame()), 14, 40, 18, LIGHTGRAY);
    }
    if (settings_.showFps) ui::Draw(TextFormat("%d FPS", GetFPS()), W - 90, H - 24, 18, Fade(WHITE, 0.6f));
    EndDrawing();
}