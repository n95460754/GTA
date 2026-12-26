#include "Audio.h"
#include "../Game/World.h"
#include "../Platform/Platform.h"
#include <algorithm>
#include <cstring>

namespace tw {

const char* Audio::stationName(int s) {
    switch (s) {
        case 0: return "RADIO OFF";
        case 1: return "NEON DRIFT FM";
        case 2: return "PALMETTO HEAT 97.3";
        case 3: return "GULF WAVE LO-FI";
        default: return "?";
    }
}

bool Audio::init(Platform* p) {
    platform_ = p;
    voices_.reserve(64);
    running_ = p && p->startAudio(sampleRate_, [this](float* out, int frames) { render(out, frames); });
    return running_;
}

void Audio::shutdown() {
    if (platform_ && running_) platform_->stopAudio();
    running_ = false;
}

void Audio::update(World& w, float dt) {
    (void)dt;
    Params p;
    p.master = w.settings.masterVolume;
    p.sfx = w.settings.sfxVolume;
    Vec3 lis = w.camPos;
    Vec3 fwd = w.camFwd;
    Vec3 right = normalize(cross(fwd, Vec3(0, 1, 0)));
    if (Vehicle* v = w.playerVehicle()) {
        const VehicleSpec& s = v->spec();
        p.engineKind = (int)s.kind;
        p.engineRpm = v->rpm;
        p.engineThrottle = v->ctl.throttle;
        p.engineVol = v->engineOn ? 1.f : 0.f;
        if (s.kind == VehicleKind::Heli) { p.engineRpm = v->rotor; p.engineVol = v->rotor; }
        p.station = w.radioStation;
        p.musicVol = w.settings.musicVolume;
    }
    float bestSiren = 0;
    for (const Vehicle& v : w.vehicles) {
        if (!v.active || !v.sirenOn || v.destroyed || v.spec().kind == VehicleKind::Heli) continue;
        float d = length(v.pos - lis);
        float vol = clampf(1.f - d / 220.f, 0.f, 1.f);
        vol *= vol;
        if (vol > bestSiren) { bestSiren = vol; p.sirenPan = clampf(dot(normalize(v.pos - lis), right), -1.f, 1.f); }
    }
    p.sirenVol = bestSiren;
    p.rain = w.env.rain;
    p.wind = clampf(w.env.wind * 0.3f + (lis.y > 30.f ? 0.4f : 0.f), 0.f, 1.f);
    float coast = w.city.coastX(lis.z);
    p.ocean = clampf(1.f - std::fabs(lis.x - coast) / 160.f, 0.f, 1.f);
    District d = w.city.districtAt(lis.x, lis.z);
    p.city = (d == District::Downtown || d == District::OceanStrip) ? 1.f : (d == District::Swamp || d == District::Forest) ? 0.15f : 0.6f;

    std::vector<Voice> add;
    for (const SoundEvent& e : w.sounds) {
        float dist = length(e.pos - lis);
        float range = e.type == SoundType::Explosion || e.type == SoundType::Thunder ? 900.f : e.type == SoundType::Gunshot ? 400.f : 120.f;
        bool ui = e.type == SoundType::Cash || e.type == SoundType::Beep || e.type == SoundType::MissionPass || e.type == SoundType::MissionFail || e.type == SoundType::Pickup;
        float att = ui ? 1.f : clampf(1.f - dist / range, 0.f, 1.f);
        att *= att;
        if (att < 0.01f) continue;
        Voice v;
        v.type = (int)e.type; v.t = 0; v.vol = e.volume * att;
        v.pan = ui ? 0.f : clampf(dot(normalize(e.pos - lis), right), -1.f, 1.f);
        v.seed = (uint32_t)(w.time * 1000.f) ^ (uint32_t)(v.type * 7919);
        switch (e.type) {
            case SoundType::Gunshot: v.dur = 0.35f; break; case SoundType::Crash: v.dur = 0.6f; break;
            case SoundType::Explosion: v.dur = 2.0f; break; case SoundType::Horn: v.dur = 0.5f; break;
            case SoundType::Scream: v.dur = 0.7f; break; case SoundType::Footstep: v.dur = 0.06f; break;
            case SoundType::Splash: v.dur = 0.5f; break; case SoundType::Cash: v.dur = 0.35f; break;
            case SoundType::Beep: v.dur = 0.12f; break; case SoundType::Thunder: v.dur = 3.5f; break;
            case SoundType::Pickup: v.dur = 0.2f; break; case SoundType::MissionPass: v.dur = 1.4f; break;
            case SoundType::MissionFail: v.dur = 1.2f; break; case SoundType::Door: v.dur = 0.2f; break;
        }
        add.push_back(v);
    }
    w.sounds.clear();
    if (w.env.thunderJustStruck) add.push_back({(int)SoundType::Thunder, -1.2f, 3.5f, 0.9f, 0.f, 77u});
    if (!running_) return;
    std::lock_guard<std::mutex> lk(mtx_);
    params_ = p;
    pending_.insert(pending_.end(), add.begin(), add.end());
}

// ---- Generative radio ---------------------------------------------------------------------
static inline double fract(double x) { return x - std::floor(x); }
static inline float saw(double ph) { return (float)(2.0 * fract(ph) - 1.0); }
static inline float sqr(double ph) { return fract(ph) < 0.5 ? 1.f : -1.f; }
static inline float tri(double ph) { return (float)(4.0 * std::fabs(fract(ph) - 0.5) - 1.0); }
static inline float semis(float s) { return 220.f * std::pow(2.f, s / 12.f); }

float Audio::music(double t) {
    int st = cur_.station;
    if (st <= 0) return 0;
    // Chord progressions in semitones relative to A3.
    static const int progA[4][3] = {{0, 3, 7}, {-4, 0, 3}, {3, 7, 10}, {-2, 2, 5}};    // Am F C G
    static const int progB[4][3] = {{-5, -2, 2}, {-2, 2, 5}, {0, 3, 7}, {-4, 0, 3}};   // Em G Am F (minor latin feel)
    static const int progC[4][3] = {{-9, -5, -2}, {-4, 0, 3}, {-7, -3, 0}, {-5, -1, 2}};  // lofi maj7-ish voicings
    const int (*prog)[3] = st == 1 ? progA : st == 2 ? progB : progC;
    float bpm = st == 1 ? 104.f : st == 2 ? 96.f : 78.f;
    double beat = t * bpm / 60.0;
    int bar = (int)(beat / 4.0) & 3;
    double inBeat = fract(beat);
    double beatLen = 60.0 / bpm;
    double phBeat = inBeat * beatLen;                       // seconds since beat
    double sixteenth = fract(beat * 4.0) * beatLen * 0.25;  // seconds since 16th
    double eighth = fract(beat * 2.0) * beatLen * 0.5;
    int step16 = (int)(beat * 4.0) & 15;
    int beatIdx = (int)beat & 3;
    const int* ch = prog[bar];
    float out = 0;

    // Kick
    bool kick = st == 2 ? (step16 % 4 == 0) : (beatIdx == 0 || beatIdx == 2 || (st == 1 && step16 == 10));
    if (kick || (st == 1 && beatIdx % 1 == 0 && false)) {
        double kp = st == 2 ? sixteenth + 0 : (step16 == 10 ? sixteenth : phBeat);
        double phase = 48.0 * kp + 2.6 * (1.0 - std::exp(-40.0 * kp));
        out += (float)std::sin(TAU * phase) * (float)std::exp(-kp * 7.0) * 0.9f;
    }
    // Snare / clap
    bool snare = st == 2 ? (step16 == 3 || step16 == 6 || step16 == 11 || step16 == 14) : (beatIdx == 1 || beatIdx == 3) && inBeat < 0.5;
    if (snare) {
        double sp = st == 2 ? sixteenth : phBeat;
        out += noise() * (float)std::exp(-sp * (st == 3 ? 14.0 : 22.0)) * (st == 3 ? 0.25f : 0.4f);
    }
    // Hi-hats on 8ths (lofi: swung, quieter)
    {
        float n = noise();
        float hp = n - hatPrev_;
        hatPrev_ = n;
        out += hp * (float)std::exp(-eighth * 70.0) * (st == 3 ? 0.08f : 0.14f);
    }
    // Bass
    {
        float root = semis((float)ch[0] - 12.f);
        double env = std::exp(-eighth * (st == 3 ? 3.0 : 6.0));
        float b = st == 2 ? (float)std::sin(TAU * root * t) + 0.3f * saw(root * t) : saw(root * t) * 0.6f + 0.4f * sqr(root * 0.5 * t);
        out += b * (float)env * 0.32f;
    }
    // Pad / keys
    {
        float pad = 0;
        for (int k = 0; k < 3; k++) {
            float f = semis((float)ch[k] + 12.f);
            if (st == 1) pad += saw(f * 1.003 * t) + saw(f * 0.997 * t);
            else if (st == 2) pad += (float)std::sin(TAU * f * t) * (float)std::exp(-eighth * 5.0) * 2.f;
            else pad += ((float)std::sin(TAU * f * t) + 0.3f * (float)std::sin(TAU * f * 2 * t)) * (float)std::exp(-phBeat * 1.5) * 1.6f;
        }
        padLp_ += (pad - padLp_) * (st == 1 ? 0.04f : 0.3f);
        out += padLp_ * 0.09f;
    }
    // Arpeggio lead (synthwave) / tresillo stab (latin)
    if (st == 1) {
        int note = ch[step16 % 3] + 24 + ((step16 / 3) % 2) * 12;
        float f = semis((float)note);
        out += sqr(f * t) * (float)std::exp(-sixteenth * 9.0) * 0.07f;
    } else if (st == 3) {
        out += noise() * 0.012f * (noise() > 0.97f ? 6.f : 1.f);  // vinyl crackle
    }
    return out;
}

float Audio::voiceSample(Voice& v, float dtS) {
    float t = v.t;
    v.t += dtS;
    if (t < 0) return 0;
    float s = 0;
    switch ((SoundType)v.type) {
        case SoundType::Gunshot:
            s = noise() * std::exp(-t * 28.f) + std::sin(TAU * 70.f * t) * std::exp(-t * 18.f) * 0.8f;
            break;
        case SoundType::Crash: { lp3_ += (noise() - lp3_) * 0.25f; s = lp3_ * 2.2f * std::exp(-t * 6.f) + noise() * 0.3f * std::exp(-t * 20.f); } break;
        case SoundType::Explosion: { brown_ = clampf(brown_ * 0.995f + noise() * 0.06f, -1.f, 1.f); s = brown_ * 3.f * std::exp(-t * 1.8f) + noise() * std::exp(-t * 10.f) * 0.6f; } break;
        case SoundType::Horn: s = (sqr(400.0 * t) + sqr(503.0 * t)) * 0.25f * (t < v.dur - 0.05f ? 1.f : 0.f); break;
        case SoundType::Scream: s = tri((900.0 + 250.0 * std::sin(t * 30.f) - 300.0 * t) * t) * 0.35f * std::exp(-t * 2.f); break;
        case SoundType::Footstep: s = noise() * std::exp(-t * 90.f) * 0.4f; break;
        case SoundType::Splash: s = noise() * std::exp(-t * 7.f) * 0.6f; break;
        case SoundType::Cash: s = (float)std::sin(TAU * (t < 0.12f ? 1568.0 : 2093.0) * t) * 0.3f * std::exp(-std::fmod(t, 0.12f) * 12.f); break;
        case SoundType::Beep: s = (float)std::sin(TAU * 880.0 * t) * 0.3f; break;
        case SoundType::Pickup: s = (float)std::sin(TAU * (660.0 + 2000.0 * t) * t) * 0.3f; break;
        case SoundType::Door: s = noise() * std::exp(-t * 40.f) * 0.5f + (float)std::sin(TAU * 120.0 * t) * std::exp(-t * 30.f) * 0.5f; break;
        case SoundType::Thunder: { brown_ = clampf(brown_ * 0.997f + noise() * 0.05f, -1.f, 1.f); s = brown_ * 3.5f * std::exp(-t * 0.9f) * (0.6f + 0.4f * std::sin(t * 9.f)); } break;
        case SoundType::MissionPass: {
            static const float notes[4] = {523.25f, 659.25f, 783.99f, 1046.5f};
            int i = std::min(3, (int)(t / 0.18f));
            float lt = t - i * 0.18f;
            s = ((float)std::sin(TAU * notes[i] * t) + 0.4f * sqr(notes[i] * t)) * 0.22f * std::exp(-lt * (i == 3 ? 2.f : 6.f));
        } break;
        case SoundType::MissionFail: {
            static const float notes[3] = {392.f, 311.13f, 233.08f};
            int i = std::min(2, (int)(t / 0.3f));
            s = tri(notes[i] * t) * 0.3f * std::exp(-(t - i * 0.3f) * 3.f);
        } break;
    }
    float fade = clampf((v.dur - t) * 20.f, 0.f, 1.f);
    return s * v.vol * fade;
}

void Audio::render(float* out, int frames) {
    {
        std::lock_guard<std::mutex> lk(mtx_);
        cur_ = params_;
        for (const Voice& v : pending_) if (voices_.size() < 48) voices_.push_back(v);
        pending_.clear();
    }
    const float dtS = 1.f / sampleRate_;
    for (int i = 0; i < frames; i++) {
        time_ += dtS;
        float L = 0, R = 0;
        // Engine / rotor
        if (cur_.engineVol > 0.01f) {
            float e = 0;
            if (cur_.engineKind == (int)VehicleKind::Heli) {
                rotorPhase_ += dtS * (14.0 * cur_.engineRpm);
                float thump = std::pow(std::max(0.f, (float)std::sin(TAU * rotorPhase_)), 8.f);
                lp1_ += (noise() - lp1_) * 0.08f;
                e = lp1_ * thump * 3.f + (float)std::sin(TAU * 55.0 * time_) * 0.15f * cur_.engineRpm;
            } else {
                float base = cur_.engineKind == (int)VehicleKind::Bike ? 70.f : cur_.engineKind == (int)VehicleKind::Boat ? 35.f : 42.f;
                float f = base + cur_.engineRpm * base * 3.2f;
                enginePhase_ += dtS * f;
                subPhase_ += dtS * f * 0.5;
                float raw = saw(enginePhase_) * 0.6f + sqr(subPhase_) * 0.4f;
                if (cur_.engineKind == (int)VehicleKind::Boat) raw += noise() * 0.3f;
                lp1_ += (raw - lp1_) * (0.08f + cur_.engineThrottle * 0.15f);
                e = lp1_ * (0.35f + cur_.engineThrottle * 0.35f);
            }
            e *= cur_.engineVol * 0.5f * cur_.sfx;
            L += e; R += e;
        }
        // Siren (wail)
        if (cur_.sirenVol > 0.01f) {
            float sweep = 0.5f + 0.5f * (float)std::sin(TAU * time_ / 3.2);
            sirenPhase_ += dtS * (650.0 + 650.0 * sweep);
            float s = tri(sirenPhase_) * 0.22f * cur_.sirenVol * cur_.sfx;
            L += s * (1.f - std::max(0.f, cur_.sirenPan)); R += s * (1.f + std::min(0.f, cur_.sirenPan));
        }
        // Ambience
        float n = noise();
        brown_ = clampf(brown_ * 0.996f + n * 0.03f, -1.f, 1.f);
        rainLp_ += (n - rainLp_) * 0.5f;
        float amb = (n - rainLp_) * cur_.rain * 0.25f;
        amb += brown_ * (cur_.wind * 0.35f + cur_.city * 0.12f);
        amb += brown_ * cur_.ocean * 0.5f * (0.6f + 0.4f * (float)std::sin(time_ * 0.6));
        amb *= cur_.sfx;
        L += amb; R += amb;
        // Radio
        if (cur_.station > 0 && cur_.musicVol > 0.01f) {
            float m = music(time_) * cur_.musicVol * 0.8f;
            L += m; R += m;
        }
        // One-shots
        for (Voice& v : voices_) {
            float s = voiceSample(v, dtS) * cur_.sfx;
            L += s * (1.f - std::max(0.f, v.pan) * 0.7f);
            R += s * (1.f + std::min(0.f, v.pan) * 0.7f);
        }
        float g = cur_.paused ? 0.f : cur_.master;
        out[i * 2] = std::tanh(L * g);
        out[i * 2 + 1] = std::tanh(R * g);
    }
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.t >= v.dur; }), voices_.end());
}

}  // namespace tw
