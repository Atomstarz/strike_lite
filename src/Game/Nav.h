#pragma once
// Навигация ботов: сетка 1x1 м по уровню, A*, спрямление пути.
#include <vector>
#include <glm/glm.hpp>
#include "Game/Level.h"

class Nav {
public:
    explicit Nav(const Level& lv);
    void rebuild();   // пересобрать сетку проходимости после смены карты (Level заменён «на месте»)
    // Путь от from к to (без стартовой точки). Пусто — пути нет.
    std::vector<glm::vec3> findPath(const glm::vec3& from, const glm::vec3& to) const;
    bool blocked(int cx, int cz) const { return blocked_[cz * n_ + cx] != 0; }
    int size() const { return n_; }
private:
    int cell(float v) const;
    void nearestFree(int& cx, int& cz) const;
    bool lineClear(const glm::vec3& a, const glm::vec3& b) const;
    const Level& lv_;
    int n_;
    std::vector<char> blocked_;
    // Буферы A* переиспользуются между вызовами (метки поколений вместо очистки массивов): нет аллокаций в горячем пути.
    // Из-за этого findPath не потокобезопасен — вызывается только из главного потока.
    mutable std::vector<float> cost_;
    mutable std::vector<int> parent_;
    mutable std::vector<unsigned> seen_, closed_;
    mutable unsigned stamp_ = 0;
    mutable std::vector<std::pair<float, int>> heap_;
    std::vector<AABB> lowBoxes_;      // только объекты, пересекающие высоту бота (0.5 м): их и проверяем лучами
};
