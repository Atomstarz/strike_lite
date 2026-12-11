#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "Net/Net1v1.h"
#include <algorithm>
#include <chrono>
#include <cstring>

namespace {
constexpr uint8_t kMagic[4] = {'S', 'L', 'M', 'P'};
constexpr uint8_t kProtoVer = 2;   // 2: в состояние добавлены mapId, rewardPct, startMoney100
enum PktType : uint8_t { kHello = 1, kState = 3, kEvent = 4, kAck = 5, kBye = 6 };

#ifdef _WIN32
using SockT = SOCKET;
constexpr SockT kBadSock = INVALID_SOCKET;
void closeSock(SockT s) { if (s != kBadSock) ::closesocket(s); }
bool setNonBlock(SockT s) { u_long m = 1; return ::ioctlsocket(s, FIONBIO, &m) == 0; }
int lastSockErr() { return ::WSAGetLastError(); }
bool isWouldBlock(int e) { return e == WSAEWOULDBLOCK; }
bool isConnReset(int e) { return e == WSAECONNRESET; }
#else
using SockT = int;
constexpr SockT kBadSock = -1;
void closeSock(SockT s) { if (s != kBadSock) ::close(s); }
bool setNonBlock(SockT s) {
    int f = ::fcntl(s, F_GETFL, 0);
    return f >= 0 && ::fcntl(s, F_SETFL, f | O_NONBLOCK) == 0;
}
int lastSockErr() { return errno; }
bool isWouldBlock(int e) { return e == EAGAIN || e == EWOULDBLOCK; }
bool isConnReset(int e) { return e == ECONNREFUSED || e == ECONNRESET; }
#endif

uint32_t nowMs() {
    using namespace std::chrono;
    static const auto t0 = steady_clock::now();
    return (uint32_t)duration_cast<milliseconds>(steady_clock::now() - t0).count();
}

struct BufW {
    uint8_t data[160];
    size_t pos = 0;
    void u8(uint8_t v) { data[pos++] = v; }
    void u32(uint32_t v) { std::memcpy(data + pos, &v, 4); pos += 4; }
    void f32(float v) { std::memcpy(data + pos, &v, 4); pos += 4; }
    void header(uint8_t type) {
        std::memcpy(data, kMagic, 4);
        pos = 4;
        u8(kProtoVer);
        u8(type);
    }
};

struct BufR {
    const uint8_t* data;
    size_t len, pos = 0;
    bool ok(size_t n) const { return pos + n <= len; }
    uint8_t u8() { return data[pos++]; }
    uint32_t u32() { uint32_t v; std::memcpy(&v, data + pos, 4); pos += 4; return v; }
    float f32() { float v; std::memcpy(&v, data + pos, 4); pos += 4; return v; }
};

bool parseHostPort(const std::string& raw, std::string& host, std::string& port) {
    size_t a = raw.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return false;
    size_t b = raw.find_last_not_of(" \t\r\n");
    std::string s = raw.substr(a, b - a + 1);
    if (s.rfind("udp://", 0) == 0) s = s.substr(6);
    else if (s.rfind("tcp://", 0) == 0) s = s.substr(6);
    auto col = s.rfind(':');
    if (col == std::string::npos) {
        host = s;
        port = "27015";
    } else {
        host = s.substr(0, col);
        port = s.substr(col + 1);
    }
    if (host.empty() || port.empty()) return false;
    for (char c : port) if (c < '0' || c > '9') return false;
    int p = 0;
    try { p = std::stoi(port); } catch (...) { return false; }
    return p >= 1 && p <= 65535;
}

void writeState(BufW& w, const NetState& s, uint32_t tSend, uint32_t tEcho) {
    w.header(kState);
    w.u32(tSend); w.u32(tEcho);
    w.f32(s.x); w.f32(s.y); w.f32(s.z); w.f32(s.yaw); w.f32(s.pitch);
    w.f32(s.hp); w.f32(s.armor); w.f32(s.phaseT); w.f32(s.roundTime);
    w.u8(s.flags); w.u8(s.weaponIdx); w.u8(s.roundNo); w.u8(s.phase);
    w.u8(s.scoreAtk); w.u8(s.scoreDef); w.u8(s.roundWinner); w.u8(s.matchWinner);
    w.u8(s.roundsToWin); w.u8(s.connected);
    w.u32(s.roundGen);
    w.u8(s.mapId); w.u8(s.rewardPct); w.u8(s.startMoney100);
}

bool readState(BufR& r, NetState& s, uint32_t& tSend, uint32_t& tEcho) {
    if (!r.ok(8 + 9 * 4 + 10 + 4 + 3)) return false;
    tSend = r.u32(); tEcho = r.u32();
    s.x = r.f32(); s.y = r.f32(); s.z = r.f32(); s.yaw = r.f32(); s.pitch = r.f32();
    s.hp = r.f32(); s.armor = r.f32(); s.phaseT = r.f32(); s.roundTime = r.f32();
    s.flags = r.u8(); s.weaponIdx = r.u8(); s.roundNo = r.u8(); s.phase = r.u8();
    s.scoreAtk = r.u8(); s.scoreDef = r.u8(); s.roundWinner = r.u8(); s.matchWinner = r.u8();
    s.roundsToWin = r.u8(); s.connected = r.u8();
    s.roundGen = r.u32();
    s.mapId = r.u8(); s.rewardPct = r.u8(); s.startMoney100 = r.u8();
    return true;
}

void writeEvent(BufW& w, const NetEvent& e) {
    w.header(kEvent);
    w.u32(e.id);
    w.u8(e.kind); w.u8(e.flags); w.u8(e.sound); w.u8(e.weaponIdx);
    w.f32(e.damage); w.f32(e.armorPen);
    w.f32(e.fx); w.f32(e.fy); w.f32(e.fz);
    w.f32(e.tx); w.f32(e.ty); w.f32(e.tz);
}

bool readEvent(BufR& r, NetEvent& e) {
    if (!r.ok(4 + 4 + 8 * 4)) return false;
    e.id = r.u32();
    e.kind = r.u8(); e.flags = r.u8(); e.sound = r.u8(); e.weaponIdx = r.u8();
    e.damage = r.f32(); e.armorPen = r.f32();
    e.fx = r.f32(); e.fy = r.f32(); e.fz = r.f32();
    e.tx = r.f32(); e.ty = r.f32(); e.tz = r.f32();
    return true;
}
} // namespace

struct Net1v1::Impl {
    struct PendingEv { NetEvent ev; float timer = 0.f; int retries = 0; };
    SockT sock = kBadSock;
    sockaddr_in peer{};
    bool active = false, isHost = false, hasPeer = false, connected = false, timedOut = false, justConnected = false;
    uint32_t sessionId = 1, peerSession = 0, nextEventId = 0, lastPeerMs = 0;
    float sendTimer = 0.f, helloTimer = 0.f, sinceRecv = 0.f, smoothPing = 0.f;
    NetState remote{};
    std::vector<PendingEv> outbox;
    std::vector<uint32_t> seenIds;

#ifdef _WIN32
    bool wsaOk = false;
    Impl() { WSADATA d{}; wsaOk = (::WSAStartup(MAKEWORD(2, 2), &d) == 0); }
    ~Impl() { close(); if (wsaOk) ::WSACleanup(); }
#else
    ~Impl() { close(); }
#endif

    void sendRaw(const uint8_t* data, size_t len, const sockaddr_in& to) {
        if (sock == kBadSock) return;
#ifdef _WIN32
        ::sendto(sock, reinterpret_cast<const char*>(data), (int)len, 0,
                 reinterpret_cast<const sockaddr*>(&to), (int)sizeof(to));
#else
        ::sendto(sock, reinterpret_cast<const char*>(data), len, 0,
                 reinterpret_cast<const sockaddr*>(&to), (socklen_t)sizeof(to));
#endif
    }
    void sendHello() {
        if (!hasPeer) return;
        BufW w; w.header(kHello); w.u32(sessionId); w.u32(nowMs());
        sendRaw(w.data, w.pos, peer);
    }
    void sendAck(uint32_t id, const sockaddr_in& to) {
        BufW w; w.header(kAck); w.u32(id);
        sendRaw(w.data, w.pos, to);
    }
    void sendState(const NetState& ls) {
        if (!hasPeer) return;
        BufW w; writeState(w, ls, nowMs(), lastPeerMs);
        sendRaw(w.data, w.pos, peer);
    }
    void close() {
        if (active && hasPeer) {
            BufW w; w.header(kBye);
            sendRaw(w.data, w.pos, peer);
            sendRaw(w.data, w.pos, peer);
        }
        closeSock(sock);
        sock = kBadSock;
        active = isHost = hasPeer = connected = timedOut = justConnected = false;
        peerSession = nextEventId = lastPeerMs = 0;
        sendTimer = helloTimer = sinceRecv = smoothPing = 0.f;
        outbox.clear();
        seenIds.clear();
        remote = NetState{};
    }
};

Net1v1::Net1v1() : impl_(new Impl) {}
Net1v1::~Net1v1() { delete impl_; }

bool Net1v1::host(uint16_t port, std::string& err) {
    impl_->close();
    SockT s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kBadSock) { err = "Failed to create UDP socket"; return false; }
    int one = 1;
    ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one), sizeof(one));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        closeSock(s);
        err = "Port " + std::to_string(port) + " is busy or blocked";
        return false;
    }
    setNonBlock(s);
    impl_->sock = s;
    impl_->active = true;
    impl_->isHost = true;
    impl_->sessionId = nowMs() ^ 0x5A3C19F1u;
    if (impl_->sessionId == 0) impl_->sessionId = 1;
    return true;
}

bool Net1v1::join(const std::string& hostPort, std::string& err) {
    impl_->close();
    std::string h, p;
    if (!parseHostPort(hostPort, h, p)) {
        err = "Invalid address (expected host:port)";
        return false;
    }
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    if (::getaddrinfo(h.c_str(), p.c_str(), &hints, &res) != 0 || !res) {
        err = "Cannot resolve host: " + h;
        return false;
    }
    sockaddr_in target{};
    std::memcpy(&target, res->ai_addr, sizeof(target));
    ::freeaddrinfo(res);

    SockT s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kBadSock) { err = "Failed to create UDP socket"; return false; }
    setNonBlock(s);
    impl_->sock = s;
    impl_->peer = target;
    impl_->hasPeer = true;
    impl_->active = true;
    impl_->isHost = false;
    impl_->sessionId = nowMs() ^ 0x2F71A3D5u;
    if (impl_->sessionId == 0) impl_->sessionId = 2;
    impl_->sendHello();
    return true;
}

void Net1v1::close() { impl_->close(); }

void Net1v1::sendStateNow(const NetState& localState) {
    if (impl_->active && impl_->connected) impl_->sendState(localState);
}

void Net1v1::sendEvent(const NetEvent& evIn) {
    if (!impl_->active || !impl_->connected) return;
    NetEvent ev = evIn;
    ev.id = ++impl_->nextEventId;
    if (impl_->outbox.size() >= 32) impl_->outbox.erase(impl_->outbox.begin());
    impl_->outbox.push_back({ev, 0.f, 0});
    BufW w; writeEvent(w, ev);
    impl_->sendRaw(w.data, w.pos, impl_->peer);
}

void Net1v1::poll(float dt, const NetState& localState, std::vector<NetEvent>& outEvents) {
    outEvents.clear();
    if (!impl_->active) return;

    uint8_t buf[256];
    for (int iter = 0; iter < 128; ++iter) {
        sockaddr_in from{};
#ifdef _WIN32
        int fromLen = (int)sizeof(from);
        int n = ::recvfrom(impl_->sock, reinterpret_cast<char*>(buf), (int)sizeof(buf), 0,
                           reinterpret_cast<sockaddr*>(&from), &fromLen);
#else
        socklen_t fromLen = sizeof(from);
        int n = (int)::recvfrom(impl_->sock, reinterpret_cast<char*>(buf), sizeof(buf), 0,
                                reinterpret_cast<sockaddr*>(&from), &fromLen);
#endif
        if (n < 0) {
            int e = lastSockErr();
            if (isConnReset(e)) continue;
            if (isWouldBlock(e)) break;
            break;
        }
        if (n < 6 || std::memcmp(buf, kMagic, 4) != 0 || buf[4] != kProtoVer) continue;
        uint8_t type = buf[5];
        BufR r{buf, (size_t)n, 6};

        if (type == kHello && impl_->isHost) {
            if (!r.ok(8)) continue;
            uint32_t sid = r.u32();
            impl_->lastPeerMs = r.u32();
            bool fresh = !impl_->connected || sid != impl_->peerSession;
            impl_->peer = from;
            impl_->hasPeer = true;
            impl_->connected = true;
            impl_->timedOut = false;
            impl_->sinceRecv = 0.f;
            if (fresh) {
                impl_->peerSession = sid;
                impl_->justConnected = true;
                impl_->outbox.clear();
                impl_->seenIds.clear();
                impl_->nextEventId = 0;
            }
            impl_->sendState(localState);
        } else if (type == kState) {
            NetState st; uint32_t tSend = 0, tEcho = 0;
            if (!readState(r, st, tSend, tEcho)) continue;
            bool wasConn = impl_->connected;
            if (impl_->isHost) {
                impl_->peer = from;
                impl_->hasPeer = true;
            }
            impl_->connected = true;
            impl_->timedOut = false;
            impl_->sinceRecv = 0.f;
            if (!wasConn) impl_->justConnected = true;
            impl_->lastPeerMs = tSend;
            if (tEcho != 0) {
                uint32_t rtt = nowMs() - tEcho;
                if (rtt < 5000)
                    impl_->smoothPing = impl_->smoothPing <= 0.1f ? (float)rtt : (impl_->smoothPing * 0.85f + (float)rtt * 0.15f);
            }
            impl_->remote = st;
        } else if (type == kEvent) {
            NetEvent ev;
            if (!readEvent(r, ev)) continue;
            impl_->sinceRecv = 0.f;
            impl_->sendAck(ev.id, from);
            if (std::find(impl_->seenIds.begin(), impl_->seenIds.end(), ev.id) == impl_->seenIds.end()) {
                impl_->seenIds.push_back(ev.id);
                if (impl_->seenIds.size() > 128) impl_->seenIds.erase(impl_->seenIds.begin());
                outEvents.push_back(ev);
            }
        } else if (type == kAck) {
            if (!r.ok(4)) continue;
            uint32_t id = r.u32();
            impl_->sinceRecv = 0.f;
            impl_->outbox.erase(std::remove_if(impl_->outbox.begin(), impl_->outbox.end(),
                                               [id](const Impl::PendingEv& p) { return p.ev.id == id; }),
                                impl_->outbox.end());
        } else if (type == kBye) {
            if (impl_->connected) { impl_->connected = false; impl_->timedOut = true; }
        }
    }

    if (impl_->connected) {
        impl_->sinceRecv += dt;
        if (impl_->sinceRecv > 6.f) {
            impl_->connected = false;
            impl_->timedOut = true;
            impl_->outbox.clear();
            return;
        }
        impl_->sendTimer += dt;
        if (impl_->sendTimer >= 0.016f) {
            impl_->sendTimer = 0.f;
            impl_->sendState(localState);
        }
        for (auto it = impl_->outbox.begin(); it != impl_->outbox.end(); ) {
            it->timer += dt;
            if (it->timer >= 0.06f) {
                it->timer = 0.f;
                if (++it->retries > 40) { it = impl_->outbox.erase(it); continue; }
                BufW w; writeEvent(w, it->ev);
                impl_->sendRaw(w.data, w.pos, impl_->peer);
            }
            ++it;
        }
    } else if (!impl_->isHost && !impl_->timedOut) {
        impl_->helloTimer += dt;
        if (impl_->helloTimer >= 0.25f) {
            impl_->helloTimer = 0.f;
            impl_->sendHello();
        }
    }
}

bool Net1v1::active() const { return impl_->active; }
bool Net1v1::isHost() const { return impl_->isHost; }
bool Net1v1::connected() const { return impl_->connected; }
bool Net1v1::timedOut() const { return impl_->timedOut; }
bool Net1v1::consumeJustConnected() { bool r = impl_->justConnected; impl_->justConnected = false; return r; }
int Net1v1::pingMs() const { return (int)(impl_->smoothPing + 0.5f); }
const NetState& Net1v1::remoteState() const { return impl_->remote; }