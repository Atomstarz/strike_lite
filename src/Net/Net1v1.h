#pragma once
// Лёгкий UDP-транспорт для дуэли 1v1 (Linux POSIX + Windows Winsock2).
// Поддерживает IP и DNS-адреса туннелей (например, playit.gg: host.gl.at.ply.gg:12345).
#include <cstdint>
#include <string>
#include <vector>

struct NetState {
    float x = 0.f, y = 0.f, z = 0.f;
    float yaw = 0.f, pitch = 0.f;
    float hp = 100.f, armor = 0.f;
    uint8_t flags = 0;         // bit0: alive, bit1: rifle, bit2: crouching, bit3: scoped
    uint8_t weaponIdx = 0;
    uint8_t roundNo = 0;
    uint8_t phase = 0;         // 0 Freeze, 1 Live, 2 RoundEnd
    float phaseT = 0.f, roundTime = 0.f;
    uint8_t scoreAtk = 0, scoreDef = 0;
    uint8_t roundWinner = 255, matchWinner = 255;
    uint8_t roundsToWin = 6;
    uint8_t connected = 0;
    uint32_t roundGen = 0;
    // Настройки хоста: клиент применяет их у себя (карта, множитель наград, стартовые деньги / 100)
    uint8_t mapId = 0;
    uint8_t rewardPct = 100;
    uint8_t startMoney100 = 35;
};

struct NetEvent {
    uint32_t id = 0;
    uint8_t kind = 0;          // 1=ShotVisual, 2=HitDamage, 3=RematchReq
    uint8_t flags = 0;         // bit0: head, bit1: wallbang, bit2: melee
    uint8_t sound = 1;
    uint8_t weaponIdx = 0;
    float damage = 0.f, armorPen = 0.5f;
    float fx = 0.f, fy = 0.f, fz = 0.f;
    float tx = 0.f, ty = 0.f, tz = 0.f;
};

class Net1v1 {
public:
    Net1v1();
    ~Net1v1();
    Net1v1(const Net1v1&) = delete;
    Net1v1& operator=(const Net1v1&) = delete;

    bool host(uint16_t port, std::string& err);
    bool join(const std::string& hostPort, std::string& err);
    void close();

    void poll(float dt, const NetState& localState, std::vector<NetEvent>& outEvents);
    void sendStateNow(const NetState& localState);
    void sendEvent(const NetEvent& ev);

    bool active() const;
    bool isHost() const;
    bool connected() const;
    bool timedOut() const;
    bool consumeJustConnected();
    int pingMs() const;
    const NetState& remoteState() const;

private:
    struct Impl;
    Impl* impl_;
};