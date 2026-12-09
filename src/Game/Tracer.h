#pragma once
// Трассер выстрела и частицы попаданий (визуальные эффекты).
#include <glm/glm.hpp>
struct Tracer {
    glm::vec3 from, to;
    float life;
    bool enemy;
};
struct Particle {              // осколки/пыль/искры при попадании
    glm::vec3 pos, vel, color; // цвет 0..255
    float life, maxLife, size;
};
