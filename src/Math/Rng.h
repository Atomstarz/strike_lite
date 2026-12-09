#pragma once
// Простые генераторы случайных чисел.
#include <random>
namespace rng {
inline std::mt19937& gen() { static std::mt19937 g{std::random_device{}()}; return g; }
inline float range(float a, float b) { return std::uniform_real_distribution<float>(a, b)(gen()); }
inline int rangeInt(int a, int b) { return std::uniform_int_distribution<int>(a, b)(gen()); }
}
