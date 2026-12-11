#include "Game/Level.h"
#include <algorithm>
#include "Math/Rng.h"

void Level::addBox(float cx, float cz, float sx, float sz, float h, Mat m, glm::vec3 color) {
    boxes_.push_back({{{cx - sx / 2, 0.f, cz - sz / 2}, {cx + sx / 2, h, cz + sz / 2}}, color, m});
}
void Level::addBoxY(float x0, float y0, float z0, float x1, float y1, float z1, Mat m, glm::vec3 color) {
    boxes_.push_back({{{x0, y0, z0}, {x1, y1, z1}}, color, m});
}
// Лестница: шаг 0.4 м (авто-подъём до 0.45 м), глубина 0.75 м; поднимается в сторону dirZ (+1/-1).
void Level::addStairs(float x0, float x1, float zStart, float dirZ, int steps, Mat m, glm::vec3 color) {
    const float run = 0.75f, rise = 0.4f;
    float zEnd = zStart + dirZ * steps * run;
    for (int i = 0; i < steps; ++i) {
        float zi = zStart + dirZ * i * run;
        addBoxY(x0, 0.f, std::min(zi, zEnd), x1, rise * (float)(i + 1), std::max(zi, zEnd), m, color);
    }
}

Level::Level(int mapId) {
    switch (mapId) {
        case 1: buildDepot(); break;
        case 2: buildSilo(); break;
        case 3: buildObelisk(); break;
        default: buildCitadel(); break;
    }
}

bool Level::overlapsAny(const AABB& a) const {
    for (const auto& b : boxes_) if (aabbOverlap(a, b.box)) return true;
    return false;
}

void Level::resolve(glm::vec3& pos, glm::vec3& vel, float r, float h, int axis, float delta, bool& ground) const {
    const float eps = 1e-4f;
    for (const auto& lb : boxes_) {
        if (!aabbOverlap(makeBody(pos, r, h), lb.box)) continue;
        if (axis == 0 || axis == 2) {
            // Авто-подъём на ступень/бордюр (как в CS): если верх бокса не выше kStepHeight и над ним свободно — встаём на него
            float rise = lb.box.max.y - pos.y;
            if (delta != 0.f && vel.y <= 0.1f && rise > 0.f && rise <= kStepHeight) {
                glm::vec3 up = pos; up.y = lb.box.max.y + eps;
                if (!overlapsAny(makeBody(up, r, h))) { pos = up; continue; }
            }
        }
        if (axis == 0) {
            if (delta > 0) pos.x = lb.box.min.x - r - eps; else if (delta < 0) pos.x = lb.box.max.x + r + eps; else continue;
            vel.x = 0.f;
        } else if (axis == 2) {
            if (delta > 0) pos.z = lb.box.min.z - r - eps; else if (delta < 0) pos.z = lb.box.max.z + r + eps; else continue;
            vel.z = 0.f;
        } else {
            if (delta > 0) { pos.y = lb.box.min.y - h - eps; vel.y = 0.f; }
            else if (delta < 0) { pos.y = lb.box.max.y; vel.y = 0.f; ground = true; }
        }
    }
}

bool Level::move(glm::vec3& pos, glm::vec3& vel, float r, float h, float dt) const {
    bool ground = false;
    float d = vel.x * dt; pos.x += d; resolve(pos, vel, r, h, 0, d, ground);
    d = vel.z * dt;       pos.z += d; resolve(pos, vel, r, h, 2, d, ground);
    d = vel.y * dt;       pos.y += d; resolve(pos, vel, r, h, 1, d, ground);
    if (pos.y < 0.f) { pos.y = 0.f; if (vel.y < 0.f) vel.y = 0.f; ground = true; }
    return ground;
}

bool Level::raycast(const glm::vec3& o, const glm::vec3& d, float maxDist, float& tOut) const {
    bool hit = false;
    float best = maxDist, t = 0.f;
    for (const auto& b : boxes_)
        if (rayAABB(o, d, b.box, t) && t < best) { best = t; hit = true; }
    if (d.y < -1e-6f) {
        t = -o.y / d.y;
        if (t > 0.f && t < best) { best = t; hit = true; }
    }
    tOut = best;
    return hit;
}

std::vector<RayBoxHit> Level::rayBoxes(const glm::vec3& o, const glm::vec3& d, float maxDist) const {
    std::vector<RayBoxHit> out;
    for (const auto& b : boxes_) {
        float tin, tout;
        if (rayAABBSpan(o, d, b.box, tin, tout) && tin < maxDist) out.push_back({tin, tout, &b});
    }
    std::sort(out.begin(), out.end(), [](const RayBoxHit& a, const RayBoxHit& c) { return a.tIn < c.tIn; });
    return out;
}

glm::vec3 Level::randomOpenPoint() const {
    for (int i = 0; i < 40; ++i) {
        float x = rng::range(-kHalfSize + 2.5f, kHalfSize - 2.5f), z = rng::range(-kHalfSize + 2.5f, kHalfSize - 2.5f);
        AABB probe{{x - 0.8f, 0.f, z - 0.8f}, {x + 0.8f, 3.f, z + 0.8f}};
        if (!overlapsAny(probe)) return {x, 0.f, z};
    }
    return {0.f, 0.f, -17.f};
}
