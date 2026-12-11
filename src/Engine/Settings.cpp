#include "Engine/Settings.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>

// Коды клавиш raylib: W=87 S=83 A=65 D=68 Space=32 LCtrl=341 LShift=340 R=82 E=69 B=66 F=70
std::array<int, kActionCount> Settings::defaultKeys() {
    return {87, 83, 65, 68, 32, 341, 340, 82, 69, 66, 70};
}

const char* Settings::actionName(int a) {
    static const char* n[] = {
        "Forward", "Back", "Left", "Right", "Jump", "Crouch",
        "Walk (quiet)", "Reload", "Use / Plant / Defuse", "Buy menu", "Inspect weapon"
    };
    return n[a];
}

static const char* keyId[] = {
    "key_forward", "key_back", "key_left", "key_right", "key_jump", "key_crouch",
    "key_quiet", "key_reload", "key_use", "key_buy", "key_inspect"
};

Settings Settings::load(const std::string& path) {
    Settings s;
    std::map<std::string, std::string> kv;
    std::ifstream f(std::filesystem::u8path(path));
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq != std::string::npos) kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    auto getF = [&](const char* k, float& v) { auto it = kv.find(k); if (it != kv.end()) try { v = std::stof(it->second); } catch (...) {} };
    auto getI = [&](const char* k, int& v) { auto it = kv.find(k); if (it != kv.end()) try { v = std::stoi(it->second); } catch (...) {} };
    auto getB = [&](const char* k, bool& v) { int t = v; getI(k, t); v = t != 0; };

    getF("sensitivity", s.sensitivity); getF("zoom_sens", s.zoomSens);
    getB("invert_y", s.invertY); getB("toggle_aim", s.toggleAim); getB("toggle_crouch", s.toggleCrouch);
    getI("res_w", s.resW); getI("res_h", s.resH);
    getI("display_mode", s.displayMode); getB("fullscreen", s.fullscreen); getB("vsync", s.vsync);
    getF("fov", s.fov); getI("max_fps", s.maxFps); getB("show_fps", s.showFps); getI("quality", s.quality); getB("msaa", s.msaa); getI("enemy_color", s.enemyColor);
    getF("volume", s.volume);
    getI("cross_size", s.crossSize); getI("cross_thick", s.crossThick); getI("cross_gap", s.crossGap);
    getI("cross_color", s.crossColor); getI("cross_alpha", s.crossAlpha);
    getB("cross_dynamic", s.crossDynamic); getB("cross_dot", s.crossDot); getB("cross_outline", s.crossOutline); getB("cross_t", s.crossT);
    getI("difficulty", s.difficulty); getB("show_hints", s.showHints);
    getI("mode", s.mode); getI("map", s.map); getI("side", s.side); getI("enemy_bots", s.enemyBots); getI("ally_bots", s.allyBots); getI("rounds_to_win", s.roundsToWin);
    getI("rule_round_time", s.ruleRoundTime); getI("rule_freeze", s.ruleFreeze); getI("rule_start_money", s.ruleStartMoney);
    getI("rule_reward_pct", s.ruleRewardPct); getI("rule_bomb_time", s.ruleBombTime); getI("rule_plant_time", s.rulePlantTime);
    getI("rule_defuse_time", s.ruleDefuseTime); getI("rule_capture_time", s.ruleCaptureTime); getI("rule_core_hp", s.ruleCoreHp);
    { auto it = kv.find("mp_addr"); if (it != kv.end() && !it->second.empty()) s.mpAddr = it->second; }
    getI("mp_port", s.mpPort);

    for (int i = 0; i < kActionCount; ++i) getI(keyId[i], s.keys[i]);
    int sensV = 0; getI("sens_v", sensV);
    if (sensV < 2) { s.sensitivity = 2.00f; s.zoomSens = 1.00f; }
    int dispV = 0; getI("disp_v", dispV);
    if (dispV < 2) { s.displayMode = s.fullscreen ? 1 : 0; s.vsync = false; }
    int keysV = 0; getI("keys_v", keysV);
    if (keysV < 2) s.keys = defaultKeys();
    else if (keysV < 3) s.keys[ActInspect] = 70;

    s.sensitivity = std::clamp(s.sensitivity, 0.10f, 8.00f);
    s.zoomSens = std::clamp(s.zoomSens, 0.20f, 2.00f);
    s.resW = std::clamp(s.resW, 800, 3840); s.resH = std::clamp(s.resH, 600, 2160);
    s.displayMode = std::clamp(s.displayMode, 0, 2);
    s.fullscreen = (s.displayMode != 0);
    s.fov = std::clamp(s.fov, 60.f, 110.f);
    s.volume = std::clamp(s.volume, 0.f, 1.f);
    s.maxFps = std::clamp(s.maxFps, 0, 1000); s.quality = std::clamp(s.quality, 0, 2);
    s.crossSize = std::clamp(s.crossSize, 0, 20); s.crossThick = std::clamp(s.crossThick, 1, 6);
    s.crossGap = std::clamp(s.crossGap, -4, 12); s.crossColor = std::clamp(s.crossColor, 0, 5);
    s.crossAlpha = std::clamp(s.crossAlpha, 50, 255);
    s.difficulty = std::clamp(s.difficulty, 0, 2); s.enemyColor = std::clamp(s.enemyColor, 0, 3);
    s.mode = std::clamp(s.mode, 0, 2); s.map = std::clamp(s.map, 0, 15); s.side = std::clamp(s.side, 0, 1);
    s.enemyBots = std::clamp(s.enemyBots, 2, 5); s.allyBots = std::clamp(s.allyBots, 0, 4); s.roundsToWin = std::clamp(s.roundsToWin, 1, 15);
    s.ruleRoundTime = std::clamp(s.ruleRoundTime, 0, 600); s.ruleFreeze = std::clamp(s.ruleFreeze, 0, 60);
    s.ruleStartMoney = std::clamp(s.ruleStartMoney, 0, 16000); s.ruleRewardPct = std::clamp(s.ruleRewardPct, 10, 250);
    s.ruleBombTime = std::clamp(s.ruleBombTime, 10, 120); s.rulePlantTime = std::clamp(s.rulePlantTime, 1, 20);
    s.ruleDefuseTime = std::clamp(s.ruleDefuseTime, 1, 30); s.ruleCaptureTime = std::clamp(s.ruleCaptureTime, 3, 120);
    s.ruleCoreHp = std::clamp(s.ruleCoreHp, 100, 5000);
    s.mpPort = std::clamp(s.mpPort, 1024, 65535);
    return s;
}

void Settings::save(const std::string& path) const {
    std::ofstream f(std::filesystem::u8path(path), std::ios::trunc);
    if (!f) return;
    f << "sens_v=2\ndisp_v=2\nsensitivity=" << sensitivity << "\nzoom_sens=" << zoomSens
      << "\ninvert_y=" << invertY << "\ntoggle_aim=" << toggleAim << "\ntoggle_crouch=" << toggleCrouch
      << "\nres_w=" << resW << "\nres_h=" << resH << "\ndisplay_mode=" << displayMode << "\nfullscreen=" << (displayMode != 0)
      << "\nvsync=" << vsync << "\nfov=" << fov << "\nmax_fps=" << maxFps << "\nshow_fps=" << showFps
      << "\nquality=" << quality << "\nmsaa=" << msaa << "\nenemy_color=" << enemyColor
      << "\nvolume=" << volume
      << "\ncross_size=" << crossSize << "\ncross_thick=" << crossThick << "\ncross_gap=" << crossGap
      << "\ncross_color=" << crossColor << "\ncross_alpha=" << crossAlpha
      << "\ncross_dynamic=" << crossDynamic << "\ncross_dot=" << crossDot << "\ncross_outline=" << crossOutline << "\ncross_t=" << crossT
      << "\ndifficulty=" << difficulty << "\nshow_hints=" << showHints
      << "\nmode=" << mode << "\nmap=" << map << "\nside=" << side << "\nenemy_bots=" << enemyBots << "\nally_bots=" << allyBots
      << "\nrounds_to_win=" << roundsToWin
      << "\nrule_round_time=" << ruleRoundTime << "\nrule_freeze=" << ruleFreeze << "\nrule_start_money=" << ruleStartMoney
      << "\nrule_reward_pct=" << ruleRewardPct << "\nrule_bomb_time=" << ruleBombTime << "\nrule_plant_time=" << rulePlantTime
      << "\nrule_defuse_time=" << ruleDefuseTime << "\nrule_capture_time=" << ruleCaptureTime << "\nrule_core_hp=" << ruleCoreHp
      << "\nmp_addr=" << mpAddr << "\nmp_port=" << mpPort << "\n";
    f << "keys_v=3\n";
    for (int i = 0; i < kActionCount; ++i) f << keyId[i] << "=" << keys[i] << "\n";
}