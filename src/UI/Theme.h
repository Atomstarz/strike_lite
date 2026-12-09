#pragma once
// Тема интерфейса: сглаженный TTF-шрифт (DejaVu Sans Bold, свободная лицензия, есть кириллица),
// скруглённые панели и кнопки. Если шрифт не найден — используется стандартный шрифт raylib.
#include "raylib.h"

namespace ui {

void Init();                       // после создания окна
void Shutdown();                   // до закрытия окна
void Draw(const char* text, int x, int y, int size, Color c);          // текст со сглаживанием
void DrawShadow(const char* text, int x, int y, int size, Color c);    // текст с мягкой тенью
int Measure(const char* text, int size);

// Скруглённый прямоугольник (roundness 0..1) и контур
void Round(int x, int y, int w, int h, Color c, float roundness = 0.35f);
void RoundRect(Rectangle r, Color c, float roundness = 0.35f);
void RoundLine(Rectangle r, Color c, float thick = 2.f, float roundness = 0.35f);
// Панель с тенью и тонкой рамкой
void Panel(Rectangle r, Color fill, float roundness = 0.12f);

// Палитра
constexpr Color kAccent{245, 160, 40, 255};
constexpr Color kAccentDark{190, 110, 20, 255};
constexpr Color kPanel{16, 20, 28, 215};
constexpr Color kText{238, 240, 245, 255};
constexpr Color kTextDim{160, 168, 182, 255};

} // namespace ui
