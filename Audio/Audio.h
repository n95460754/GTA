// Fully procedural audio: engine/rotor/boat synthesis, sirens, rain, wind, ocean, one-shot
// effects and three original generative radio stations. No sample files are required.
#pragma once
#include "../Engine/Core/Math.h"
#include <mutex>
#include <vector>
#include <cstdint>

namespace tw {

class Platform;
struct World;

class Audio {
public:
    bool init(Platform* p);
    void shutdown();
    void update(World& w, float dt);   // called from the game thread every frame
    void render(float* out, int frames);  // audio thread (or offline tests)
    static const char* stationName(int s);
    static int stationCount() { return 4; }  // includes "off"
    bool running() const { return running_; }

    struct Params {
        float engineRpm = 0, engineThrottle = 0, engineVol = 0; int engineKind = 0;
        float sirenVol = 0, sirenPan = 0;
        float rain = 0, wind = 0, ocean = 0, city = 0;
        int station = 0; float musicVol = 0;
        float master = 0.8f, sfx = 0.9f;
        bool paused = false;
    };
    struct Voice { int type; float t, dur, vol, pan; uint32_t seed; };

private:
    Platform* platform_ = nullptr;
    bool running_ = false;
    std::mutex mtx_;
    Params params_;
    std::vector<Voice> pending_;
    // audio-thread state
    Params cur_;
    std::vector<Voice> voices_;
    double time_ = 0;
    double enginePhase_ = 0, subPhase_ = 0, sirenPhase_ = 0, rotorPhase_ = 0;
    float lp1_ = 0, lp2_ = 0, lp3_ = 0, brown_ = 0, padLp_ = 0, hatPrev_ = 0, rainLp_ = 0;
    uint32_t noise_ = 0x12345678;
    float noise() { noise_ ^= noise_ << 13; noise_ ^= noise_ >> 17; noise_ ^= noise_ << 5; return (noise_ & 0xFFFFFF) / 8388608.f - 1.f; }
    float music(double t);
    float voiceSample(Voice& v, float dtS);
    int sampleRate_ = 44100;
};

}  // namespace tw
