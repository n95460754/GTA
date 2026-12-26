// Day/night cycle and dynamic weather simulation.
#pragma once
#include "../Engine/Core/Math.h"
#include "../Engine/Render/Renderer.h"

namespace tw {

enum class Weather : int { Clear = 0, Cloudy, Rain, Storm, Fog, Count };
const char* weatherName(Weather w);

class Environment {
public:
    float hours = 9.5f;          // 0..24
    float minutesPerSecond = 1;  // game minutes per real second
    int day = 1;
    Weather weather = Weather::Clear, target = Weather::Clear;
    float cloud = 0.25f, rain = 0, fog = 0, wet = 0, wind = 0.6f, lightning = 0;
    float nextWeatherChange = 6.f;  // game hours until next roll
    bool lockWeather = false;

    void update(float dt, Rng& rng);
    void setWeather(Weather w, bool instant);
    float night() const;           // 0 = full day, 1 = full night
    Vec3 sunDir() const;
    Vec3 moonDir() const;
    void fillFrame(FrameParams& fp) const;
    float thunderTimer = 0;
    bool thunderJustStruck = false;  // one-frame flag for audio
};

}  // namespace tw
