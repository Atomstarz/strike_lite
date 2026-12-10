#include "Game/Nav.h"
#include <algorithm>
#include <cmath>

Nav::Nav(const Level& lv) : lv_(lv), n_((int)(2 * Level::kHalfSize)) { rebuild(); }

void Nav::rebuild() {
    const Level& lv = lv_;
    blocked_.assign((size_t)n_ * n_, 0);
    lowBoxes_.clear();
    for (const auto& b : lv.boxes()) if (b.box.min.y <= 0.5f && b.box.max.y >= 0.5f) lowBoxes_.push_back(b.box);
    cost_.assign((size_t)n_ * n_, 0.f); parent_.assign((size_t)n_ * n_, -1);
    seen_.assign((size_t)n_ * n_, 0); closed_.assign((size_t)n_ * n_, 0); heap_.reserve(512);
    for (int z = 0; z < n_; ++z)
        for (int x = 0; x < n_; ++x) {
            float x0 = x - Level::kHalfSize, z0 = z - Level::kHalfSize;
            AABB probe{{x0 - 0.4f, Level::kStepHeight + 0.05f, z0 - 0.4f}, {x0 + 1.4f, 1.0f, z0 + 1.4f}};   // ступени (до 0.45 м) не препятствие   // клетка + запас под радиус бота
            blocked_[z * n_ + x] = lv.overlapsAny(probe) ? 1 : 0;
        }
}

int Nav::cell(float v) const { return std::clamp((int)std::floor(v + Level::kHalfSize), 0, n_ - 1); }

void Nav::nearestFree(int& cx, int& cz) const {
    if (!blocked(cx, cz)) return;
    for (int r = 1; r <= 6; ++r)
        for (int dz = -r; dz <= r; ++dz)
            for (int dx = -r; dx <= r; ++dx) {
                if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
                int x = cx + dx, z = cz + dz;
                if (x < 0 || z < 0 || x >= n_ || z >= n_ || blocked(x, z)) continue;
                cx = x; cz = z; return;
            }
}

bool Nav::lineClear(const glm::vec3& a, const glm::vec3& b) const {
    glm::vec3 d = b - a; d.y = 0.f;
    float len = glm::length(d);
    if (len < 0.01f) return true;
    d = d / len;
    glm::vec3 perp(-d.z, 0.f, d.x);
    for (float off : {-0.4f, 0.f, 0.4f}) {
        glm::vec3 o = a + perp * off; o.y = 0.5f;
        float t;
        for (const AABB& b : lowBoxes_) if (rayAABB(o, d, b, t) && t < len) return false;
    }
    return true;
}

std::vector<glm::vec3> Nav::findPath(const glm::vec3& from, const glm::vec3& to) const {
    int sx = cell(from.x), sz = cell(from.z), gx = cell(to.x), gz = cell(to.z);
    nearestFree(sx, sz); nearestFree(gx, gz);
    const int s = sz * n_ + sx, g = gz * n_ + gx;
    ++stamp_;                                            // новое «поколение»: старые значения в буферах считаются недействительными
    auto cst = [&](int i) { return seen_[i] == stamp_ ? cost_[i] : 1e30f; };
    auto cmp = [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first > b.first; };   // мин-куча
    heap_.clear();
    auto heur = [&](int x, int z) {
        float dx = (float)std::abs(x - gx), dz = (float)std::abs(z - gz);
        return dx + dz - 0.586f * std::min(dx, dz);
    };
    seen_[s] = stamp_; cost_[s] = 0.f; parent_[s] = -1;
    heap_.push_back({heur(sx, sz), s});
    bool found = false;
    while (!heap_.empty()) {
        std::pop_heap(heap_.begin(), heap_.end(), cmp);
        int cur = heap_.back().second; heap_.pop_back();
        if (closed_[cur] == stamp_) continue;
        closed_[cur] = stamp_;
        if (cur == g) { found = true; break; }
        int cx = cur % n_, cz = cur / n_;
        for (int dz = -1; dz <= 1; ++dz)
            for (int dx = -1; dx <= 1; ++dx) {
                if (!dx && !dz) continue;
                int x = cx + dx, z = cz + dz;
                if (x < 0 || z < 0 || x >= n_ || z >= n_ || blocked(x, z)) continue;
                if (dx && dz && (blocked(cx + dx, cz) || blocked(cx, cz + dz))) continue;   // не режем углы
                int ni = z * n_ + x;
                float nc = cost_[cur] + (dx && dz ? 1.414f : 1.f);
                if (nc < cst(ni)) {
                    seen_[ni] = stamp_; cost_[ni] = nc; parent_[ni] = cur;
                    heap_.push_back({nc + heur(x, z), ni}); std::push_heap(heap_.begin(), heap_.end(), cmp);
                }
            }
    }
    if (!found) return {};

    std::vector<glm::vec3> pts;
    for (int c = g; c != -1; c = parent_[c])
        pts.push_back({(float)(c % n_) + 0.5f - Level::kHalfSize, 0.f, (float)(c / n_) + 0.5f - Level::kHalfSize});
    std::reverse(pts.begin(), pts.end());
    pts[0] = from;
    pts.back() = glm::vec3(to.x, 0.f, to.z);
    {   // если цель в занятой клетке, идём в ближайшую свободную
        int tx = cell(to.x), tz = cell(to.z);
        if (blocked(tx, tz)) pts.back() = pts[pts.size() >= 2 ? pts.size() - 2 : 0];
    }

    // Спрямление пути: прыгаем к самой дальней видимой точке
    std::vector<glm::vec3> out;
    size_t i = 0;
    while (i + 1 < pts.size()) {
        size_t j = std::min(pts.size() - 1, i + 14);          // ограниченная дальность проверки: не квадратично по длине пути
        while (j > i + 1 && !lineClear(pts[i], pts[j])) --j;
        out.push_back(pts[j]);
        i = j;
    }
    return out;
}
