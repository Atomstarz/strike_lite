#pragma once
// Звук: все эффекты синтезируются процедурно (без внешних ассетов).
enum class Snd { PistolShot, RifleShot, SniperShot, Knife, Reload, Beep, Hit, Headshot, EnemyShot, Hurt, Click, Count };

class Audio {
public:
    explicit Audio(float masterVolume);
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    void play(Snd id, float volume = 1.f, float pitch = 1.f, float pan = 0.5f);
    void setVolume(float v);
private:
    struct Impl;
    Impl* impl_;
};
