#pragma once
// Минимальная математика модуля движения. Только float (осознанно: единый тип во всей симуляции,
// без смешивания float/double — иначе результат зависит от порядка вычислений).
// Не компилировать с -ffast-math: детерминизм между клиентом и сервером ломается.
// Ось Y — вверх (как в игре); в Source/CS это ось Z.
#include <cmath>

namespace mv {

struct Vec3 {
    float x = 0.f, y = 0.f, z = 0.f;
};

inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(const Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec3 operator/(const Vec3& a, float s) { return {a.x / s, a.y / s, a.z / s}; }
inline float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float length(const Vec3& a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalize(const Vec3& a) {
    float l = length(a);
    return l > 1e-6f ? a / l : Vec3{};
}

// Горизонтальная скорость (в плоскости XZ) — именно её называют «скоростью» в CS.
inline float speed2D(const Vec3& v) { return std::sqrt(v.x * v.x + v.z * v.z); }

} // namespace mv
