#pragma once
// Все настройки игры; сохраняются в settings.cfg (key=value).
#include <array>
#include <string>

constexpr int kMouseBtnBase = 1000;
constexpr int kWheelUp = 1100, kWheelDown = 1101;

enum Action { ActForward, ActBack, ActLeft, ActRight, ActJump, ActCrouch, ActQuiet, ActReload, ActUse, ActBuy, ActInspect, kActionCount };

struct Settings {
    // Управление (шкала CS2: градусы за отсчёт = sensitivity * 0.022)
    float sensitivity = 2.00f;   // 0.10..8.00
    float zoomSens = 1.00f;      // 0.20..2.00
    bool invertY = false;
    bool toggleAim = false, toggleCrouch = false;
    std::array<int, kActionCount> keys = defaultKeys();
    // Видео
    int resW = 1280, resH = 720;
    int displayMode = 0;         // 0 Windowed, 1 Borderless, 2 Fullscreen
    bool fullscreen = false;
    bool vsync = false;          // по умолчанию OFF, чтобы Max FPS работал без лока на 60
    float fov = 75.f;            // 60..110
    int maxFps = 144;            // 0 = без ограничения
    bool showFps = true;
    int quality = 2;             // 0 низкая, 1 средняя, 2 высокая
    bool msaa = true;            // MSAA 4x (применяется при запуске)
    int enemyColor = 0;          // 0 красный, 1 оранжевый, 2 пурпурный, 3 жёлтый
    // Звук
    float volume = 0.6f;
    // Прицел (как в CS2)
    int crossSize = 8, crossThick = 2, crossGap = 3, crossColor = 0, crossAlpha = 235;
    bool crossDynamic = true, crossDot = false, crossOutline = true, crossT = false;
    // Игра
    int difficulty = 1;          // 0 лёгкий, 1 нормальный, 2 сложный
    bool showHints = true;
    // Матч
    int mode = 0;                // 0 разминирование, 1 пуш, 2 защита базы
    int map = 0;                 // 0 Old Town, 1 Bastion
    int side = 0;                // 0 атака, 1 защита
    int enemyBots = 5;           // 2..5
    int allyBots = 4;            // 0..4
    int roundsToWin = 6;         // 1..15
    // Правила матча (0 = авто: по режиму / по типу матча)
    int ruleRoundTime = 0;       // с; 0 = авто (разминирование 115, пуш 120, защита 150, 1v1 120)
    int ruleFreeze = 0;          // с; 0 = авто (бот-матч 10, 1v1 6)
    int ruleStartMoney = 0;      // $; 0 = авто (бот-матч 800, 1v1 3500)
    int ruleRewardPct = 100;     // % от наград за раунд
    int ruleBombTime = 40;       // с до взрыва
    int rulePlantTime = 3;       // с установки бомбы
    int ruleDefuseTime = 5;      // с разминирования (с набором — 60%)
    int ruleCaptureTime = 14;    // с захвата зоны (пуш)
    int ruleCoreHp = 600;        // прочность ядра (защита базы)
    // Мультиплеер 1v1
    std::string mpAddr = "127.0.0.1:27015";
    int mpPort = 27015;

    static std::array<int, kActionCount> defaultKeys();
    static const char* actionName(int a);
    static Settings load(const std::string& path);
    void save(const std::string& path) const;
};