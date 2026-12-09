#pragma once
// Геометрия: AABB, пересечение луча с боксом, утилиты углов.
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

constexpr float kPi = 3.14159265358979f;

struct AABB {
    glm::vec3 min, max;
    glm::vec3 center() const { return (min + max) * 0.5f; }
    glm::vec3 size() const { return max - min; }
};

inline bool aabbOverlap(const AABB& a, const AABB& b) {
    return a.min.x < b.max.x && a.max.x > b.min.x &&
           a.min.y < b.max.y && a.max.y > b.min.y &&
           a.min.z < b.max.z && a.max.z > b.min.z;
}

// Бокс персонажа: feet — точка у ног, r — полуширина, h — высота.
inline AABB makeBody(const glm::vec3& feet, float r, float h) {
    return {{feet.x - r, feet.y, feet.z - r}, {feet.x + r, feet.y + h, feet.z + r}};
}

// Метод "slab". tHit — расстояние вдоль (нормализованного) луча.
inline bool rayAABB(const glm::vec3& o, const glm::vec3& d, const AABB& b, float& tHit) {
    float tmin = 0.f, tmax = 1e30f;
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-8f) {
            if (o[i] < b.min[i] || o[i] > b.max[i]) return false;
        } else {
            float inv = 1.f / d[i];
            float t1 = (b.min[i] - o[i]) * inv;
            float t2 = (b.max[i] - o[i]) * inv;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1);
            tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    tHit = tmin;
    return true;
}

// Как rayAABB, но возвращает вход и выход луча (толщина материала = tOut - tIn).
inline bool rayAABBSpan(const glm::vec3& o, const glm::vec3& d, const AABB& b, float& tIn, float& tOut) {
    float tmin = 0.f, tmax = 1e30f;
    for (int i = 0; i < 3; ++i) {
        if (std::fabs(d[i]) < 1e-8f) {
            if (o[i] < b.min[i] || o[i] > b.max[i]) return false;
        } else {
            float inv = 1.f / d[i];
            float t1 = (b.min[i] - o[i]) * inv, t2 = (b.max[i] - o[i]) * inv;
            if (t1 > t2) std::swap(t1, t2);
            tmin = std::max(tmin, t1); tmax = std::min(tmax, t2);
            if (tmin > tmax) return false;
        }
    }
    tIn = tmin; tOut = tmax;
    return true;
}

inline float wrapAngle(float a) {
    while (a > kPi) a -= 2.f * kPi;
    while (a < -kPi) a += 2.f * kPi;
    return a;
}

// yaw=0 смотрит в -Z; положительный yaw — поворот вправо.
inline glm::vec3 forwardFromAngles(float yaw, float pitch) {
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
}
