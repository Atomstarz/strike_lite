#pragma once
// Лёгкий встроенный профилировщик кадра (std::chrono::steady_clock, одинаков на Linux и Windows).
// Каждые N секунд выдаёт строку метрик для лога; F3 в игре показывает то же на экране.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

class Profiler {
public:
    struct Stats {
        double seconds = 0, fps = 0, frameAvg = 0, frameP95 = 0, frameP99 = 0, frameMax = 0, updateAvg = 0, drawAvg = 0;
        int frames = 0;
    };
    using Clock = std::chrono::steady_clock;
    static double NowMs() { return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count(); }

    // frameMs — полное время кадра (вместе с ожиданием vsync), updateMs/drawMs — работа CPU внутри кадра.
    // Возвращает true, когда накоплено окно и можно взять last().
    bool Record(double frameMs, double updateMs, double drawMs, double windowSec = 10.0) {
        frames_.push_back((float)frameMs);
        sumUpdate_ += updateMs; sumDraw_ += drawMs; elapsed_ += frameMs / 1000.0;
        totalFrames_++; totalSec_ += frameMs / 1000.0; totalMax_ = std::max(totalMax_, frameMs);
        if (elapsed_ < windowSec) return false;
        last_ = Compute();
        frames_.clear(); sumUpdate_ = sumDraw_ = elapsed_ = 0;
        return true;
    }
    const Stats& last() const { return last_; }

    std::string Format(const Stats& s, size_t rssKB = 0) const {
        char b[256];
        std::snprintf(b, sizeof b, "perf %.0fs fps=%.1f frame_ms avg=%.2f p95=%.2f p99=%.2f max=%.2f update_ms=%.3f draw_ms=%.3f rss_mb=%.0f",
                      s.seconds, s.fps, s.frameAvg, s.frameP95, s.frameP99, s.frameMax, s.updateAvg, s.drawAvg, rssKB / 1024.0);
        return b;
    }
    std::string Overall() const {
        char b[160];
        std::snprintf(b, sizeof b, "perf total: %d frames in %.1fs, avg fps=%.1f, worst frame=%.2f ms",
                      totalFrames_, totalSec_, totalSec_ > 0 ? totalFrames_ / totalSec_ : 0.0, totalMax_);
        return b;
    }

private:
    Stats Compute() {
        Stats s;
        s.frames = (int)frames_.size();
        if (frames_.empty()) return s;
        std::vector<float> v = frames_;
        double sum = 0; for (float f : v) sum += f;
        s.seconds = elapsed_; s.frameAvg = sum / v.size(); s.fps = s.frameAvg > 0 ? 1000.0 / s.frameAvg : 0;
        size_t i95 = (size_t)(v.size() * 0.95), i99 = (size_t)(v.size() * 0.99);
        i95 = std::min(i95, v.size() - 1); i99 = std::min(i99, v.size() - 1);
        std::nth_element(v.begin(), v.begin() + i95, v.end()); s.frameP95 = v[i95];
        std::nth_element(v.begin(), v.begin() + i99, v.end()); s.frameP99 = v[i99];
        s.frameMax = *std::max_element(frames_.begin(), frames_.end());
        s.updateAvg = sumUpdate_ / v.size(); s.drawAvg = sumDraw_ / v.size();
        return s;
    }
    std::vector<float> frames_;
    double sumUpdate_ = 0, sumDraw_ = 0, elapsed_ = 0, totalSec_ = 0, totalMax_ = 0;
    int totalFrames_ = 0;
    Stats last_;
};
