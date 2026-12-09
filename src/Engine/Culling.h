#pragma once
// Отсечение невидимого и выбор детализации. Чистая математика (без raylib), поэтому тестируется отдельно.
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include "Math/Geometry.h"

namespace culling {

// Конус обзора: охватывает весь экран по диагонали (консервативно: лишнее лучше нарисовать, чем потерять).
struct ViewCone {
    glm::vec3 eye{0.f}, fwd{0.f, 0.f, -1.f};
    float halfAngle = 1.f;     // радианы, половина угла конуса
};

inline ViewCone makeViewCone(const glm::vec3& eye, const glm::vec3& fwd, float fovYDeg, float aspect) {
    float t = std::tan(fovYDeg * 0.5f * 0.0174533f);
    ViewCone v;
    v.eye = eye; v.fwd = fwd;
    v.halfAngle = std::atan(t * std::sqrt(1.f + aspect * aspect)) + 0.05f;   // небольшой запас
    return v;
}

// Расстояние от точки до ближайшей точки бокса (0, если точка внутри).
inline float distToBox(const glm::vec3& p, const AABB& b) {
    glm::vec3 c(std::clamp(p.x, b.min.x, b.max.x), std::clamp(p.y, b.min.y, b.max.y), std::clamp(p.z, b.min.z, b.max.z));
    return glm::length(p - c);
}

// Виден ли бокс (по описанной сфере и конусу обзора).
inline bool boxVisible(const ViewCone& v, const AABB& b) {
    glm::vec3 d = b.center() - v.eye;
    float r = glm::length(b.size()) * 0.5f, dist = glm::length(d);
    if (dist <= r + 0.5f) return true;                       // камера внутри/вплотную к описанной сфере
    float cosA = std::clamp(glm::dot(d, v.fwd) / dist, -1.f, 1.f);
    float angR = std::asin(std::min(1.f, r / dist));
    return std::acos(cosA) - angR <= v.halfAngle;
}

// Детализация: 0 — не рисовать, 1 — простой бокс (24 вершины), 2 — со скруглением (104 вершины).
inline int boxLod(const ViewCone& v, const AABB& b, float lodDist, float farDist) {
    if (!boxVisible(v, b)) return 0;
    float d = distToBox(v.eye, b);
    if (d > farDist) return 0;
    return d > lodDist ? 1 : 2;
}

} // namespace culling
