#pragma once
// Универсальное вертикальное меню (клавиатура + мышь).
#include <string>
#include "raylib.h"
#include <vector>

class Menu {
public:
    std::vector<std::string> items;
    int selected = 0;

    // Возвращает индекс активированного пункта или -1.
    int update();
    void draw(const std::string& title, const std::string& subtitle = "") const;
private:
    float mx_ = -1.f, my_ = -1.f;
    mutable std::vector<float> anim_;   // анимация наведения по пунктам
};
