#pragma once
// Главный класс: состояния, меню (вкл. CS2 OptionsUI и Multiplayer 1v1), матч, связь модулей.
#include <string>
#include <vector>
#include "Engine/Settings.h"
#include "Engine/Window.h"
#include "Engine/Audio.h"
#include "Engine/Input.h"
#include "Engine/Renderer.h"
#include "Engine/Profiler.h"
#include "UI/HUD.h"
#include "UI/Menu.h"
#include "UI/OptionsUI.h"
#include "Game/Level.h"
#include "Game/Nav.h"
#include "Game/Player.h"
#include "Game/Enemy.h"
#include "Game/Tracer.h"
#include "Net/Net1v1.h"

enum class OptPage { Main, Video, Audio, Controls, Keys, Crosshair, Gameplay };
enum class GameState { MainMenu, Setup, MpMenu, Playing, Paused, Options, MatchOver, Rules };
enum class Mode { Defusal = 0, Push = 1, Defense = 2 };
enum class Phase { Freeze, Live, RoundEnd };
enum class BombState { Carried, Dropped, Planted, Defused, Exploded };
enum Team { kAttack = 0, kDefend = 1 };

// Действующие правила матча: считаются из Settings (applyRules); у клиента 1v1 часть берётся из пакетов хоста.
struct Rules {
    float freezeTime = 10.f, roundEndTime = 5.f;
    float roundTime = 0.f;                       // 0 = по режиму
    float plantTime = 3.f, bombTime = 40.f, defuseTime = 5.f, defuseKitTime = 3.f;
    float captureTime = 14.f, coreMax = 600.f;
    int startMoney = 800;
    float rewardMul = 1.f;
};

struct KillMsg { std::string text; float life; int kind; };

class Game {
public:
    Game();
    ~Game();
    void run();

private:
    // --- Game.cpp ---
    void update(float dt);
    void updatePlaying(float dt);
    void stepPlaying(float dt);
    void updateOptions();
    void updateSetup();
    void updateMpMenu();
    void updateRules();
    void updateBuy();
    mv::InputState makeMoveInput() const;
    void draw();
    void enterState(GameState s);
    void openOptions(GameState from);
    void toggleBuy();

    // --- GameMatch.cpp ---
    HudData buildHud() const;
    SceneInfo buildScene() const;
    void startMatch();
    void startRound();
    void assignGoals();
    void botBuy(Enemy& e);
    void updateMatch(float dt);
    void updateBots(float dt);
    void updateObjectives(float dt);
    void endRound(int winner, const char* reason);
    void damagePlayer(float dmg, int attackerId, const glm::vec3& from);
    bool damageBot(Enemy& e, float dmg, int attackerId, const glm::vec3& from, float armorPen = 0.5f);
    void onKill(int killerId, int victimId);
    void playerShoot(float spreadDeg);
    void meleeAttack();
    void spawnImpact(const glm::vec3& pos, Mat mat, const glm::vec3& shotDir);
    bool tryBuy(int item);
    void addMoney(int id, int amount);
    void dropBombIfCarrier(int victimId, const glm::vec3& at);
    Enemy* botById(int id);
    const Enemy* botById(int id) const;
    int teamOf(int id) const;
    std::string nameOf(int id) const;
    std::string weaponNameOf(int id) const;
    int aliveCount(int team) const;
    int allyTeam() const { return playerTeam_; }
    float panFor(const glm::vec3& src) const;

    // --- 1v1 Мультиплеер ---
    void startMpHost();
    void loadMap(int id);   // заменить уровень и пересобрать навигацию
    void applyRules(bool mp);   // Settings -> rules_ (mp: значения «авто» для 1v1)
    int reward(int base) const;  // награда с учётом множителя
    void startMpJoin();
    void leaveMp();
    void startMpMatch();
    void startMpRound();
    void startMpRoundClient();
    void endMpRound(int winner, const char* reason);
    void updateMpNetwork(float dt);
    void updateMpMatch(float dt);
    void applyRemoteEvent(const NetEvent& ev);
    void damagePlayerMp(float dmg, float armorPen, const glm::vec3& from, int weaponIdx);
    NetState buildLocalNetState() const;

    // Порядок важен: settings_ -> window_ -> audio_ (деструкторы в обратном порядке)
    Settings settings_;
    Window window_;
    Audio audio_;
    Input input_;
    Renderer renderer_;
    HUD hud_;
    Level level_;
    Nav nav_;
    Player player_;
    std::vector<WeaponDef> defs_;
    std::vector<Enemy> enemies_;
    std::vector<Tracer> tracers_;
    std::vector<Particle> particles_;
    std::vector<KillMsg> feed_;
    Menu mainMenu_, setupMenu_, mpMenu_, rulesMenu_, pauseMenu_, optionsMenu_, overMenu_, buyMenu_;
    OptionsUI optionsUI_;

    GameState state_ = GameState::MainMenu, optionsReturn_ = GameState::MainMenu, rulesReturn_ = GameState::Setup;
    Rules rules_;
    int mapId_ = 0;
    std::string rulesDesc_;
    OptPage optPage_ = OptPage::Main, lastOptPage_ = OptPage::Main;
    int rebindIdx_ = -1;
    std::string optionsTitle_ = "OPTIONS";
    float zoomT_ = 0.f, curFov_ = 75.f;
    Profiler prof_;
    bool showPerf_ = false;
    float tickAcc_ = 0.f;
    bool jumpLatch_ = false;
    bool hasSession_ = false, quit_ = false, shotNoise_ = false, buyOpen_ = false;

    // --- Матч ---
    Mode mode_ = Mode::Defusal;
    int playerTeam_ = kAttack;
    Phase phase_ = Phase::Freeze;
    float phaseT_ = 0.f, roundTime_ = 0.f;
    int scoreAtk_ = 0, scoreDef_ = 0, roundNo_ = 0, roundsToWin_ = 6, matchWinner_ = -1;
    int lossAtk_ = 0, lossDef_ = 0, money_ = 800, kills_ = 0;
    int roundWinner_ = -1;
    std::string roundReason_, deathInfo_;
    bool playerDiedLastRound_ = false;
    // Бомба
    BombState bomb_ = BombState::Carried;
    int bombCarrier_ = -1, bombSite_ = 0, defuser_ = -1;
    glm::vec3 bombPos_{0.f};
    float bombTimer_ = 0.f, plantProg_ = 0.f, defuseProg_ = 0.f, beepT_ = 0.f;
    bool bombWasPlanted_ = false;
    // Пуш и защита базы
    float capture_ = 0.f, coreHp_ = 600.f;

    // --- Мультиплеер 1v1 ---
    Net1v1 net_;
    bool mpMode_ = false, mpIsHost_ = false, mpEditing_ = false, mpHasRemotePos_ = false, mpPrevRemoteAlive_ = true;
    uint32_t mpRoundGen_ = 0, mpLastRoundGen_ = 0;
    glm::vec3 mpRemoteTargetPos_{0.f};
    float mpRemoteTargetYaw_ = 0.f;
    std::string mpError_;
};