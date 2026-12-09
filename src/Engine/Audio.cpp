#include "Engine/Audio.h"
#include "raylib.h"
#include <array>
#include <cmath>

struct Audio::Impl {
    std::array<Sound, (size_t)Snd::Count> sounds{};
};

// Короткий 16-бит моно звук: частота f0->f1, смесь тона и шума, затухание.
static Sound synth(float f0, float f1, float dur, float noise, float amp) {
    const unsigned sr = 44100;
    const unsigned n = (unsigned)(dur * sr);
    short* data = (short*)RL_MALLOC(n * sizeof(short));
    float phase = 0.f;
    for (unsigned i = 0; i < n; ++i) {
        float t = (float)i / (float)n;
        float f = f0 + (f1 - f0) * t;
        phase += 2.f * 3.14159265f * f / (float)sr;
        float env = std::pow(1.f - t, 2.5f);
        float nz = (float)GetRandomValue(-1000, 1000) / 1000.f;
        float s = std::sin(phase) * (1.f - noise) + nz * noise;
        data[i] = (short)(s * env * amp * 30000.f);
    }
    Wave w = {};
    w.frameCount = n; w.sampleRate = sr; w.sampleSize = 16; w.channels = 1; w.data = data;
    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

Audio::Audio(float masterVolume) : impl_(new Impl) {
    InitAudioDevice();
    SetMasterVolume(masterVolume);
    auto& s = impl_->sounds;
    s[(int)Snd::PistolShot] = synth(900.f, 180.f, 0.14f, 0.55f, 0.8f);
    s[(int)Snd::RifleShot]  = synth(650.f, 110.f, 0.11f, 0.70f, 0.8f);
    s[(int)Snd::SniperShot] = synth(420.f, 50.f, 0.35f, 0.75f, 1.0f);
    s[(int)Snd::Knife]      = synth(300.f, 900.f, 0.18f, 0.90f, 0.35f);
    s[(int)Snd::Reload]     = synth(320.f, 240.f, 0.09f, 0.30f, 0.6f);
    s[(int)Snd::Beep]       = synth(1700.f, 1700.f, 0.07f, 0.00f, 0.55f);
    s[(int)Snd::Hit]        = synth(1300.f, 900.f, 0.05f, 0.00f, 0.5f);
    s[(int)Snd::Headshot]   = synth(2000.f, 1500.f, 0.12f, 0.00f, 0.6f);
    s[(int)Snd::EnemyShot]  = synth(750.f, 140.f, 0.12f, 0.60f, 0.7f);
    s[(int)Snd::Hurt]       = synth(220.f, 90.f, 0.22f, 0.30f, 0.8f);
    s[(int)Snd::Click]      = synth(1500.f, 1200.f, 0.03f, 0.40f, 0.4f);
}

Audio::~Audio() {
    for (auto& s : impl_->sounds) UnloadSound(s);
    delete impl_;
    CloseAudioDevice();     // закрываем аудиоустройство
}

void Audio::play(Snd id, float volume, float pitch, float pan) {
    Sound& s = impl_->sounds[(int)id];
    SetSoundVolume(s, volume);
    SetSoundPitch(s, pitch);
    SetSoundPan(s, pan);
    PlaySound(s);
}

void Audio::setVolume(float v) { SetMasterVolume(v); }
