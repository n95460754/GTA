#include "Environment.h"

namespace tw {

const char* weatherName(Weather w) {
    switch (w) {
        case Weather::Clear: return "CLEAR"; case Weather::Cloudy: return "CLOUDY"; case Weather::Rain: return "RAIN";
        case Weather::Storm: return "STORM"; case Weather::Fog: return "FOG"; default: return "?";
    }
}

static void weatherTargets(Weather w, float& cloud, float& rain, float& fog, float& wind) {
    switch (w) {
        case Weather::Clear: cloud = 0.2f; rain = 0; fog = 0; wind = 0.5f; break;
        case Weather::Cloudy: cloud = 0.7f; rain = 0; fog = 0.1f; wind = 0.9f; break;
        case Weather::Rain: cloud = 0.9f; rain = 0.65f; fog = 0.25f; wind = 1.2f; break;
        case Weather::Storm: cloud = 1.0f; rain = 1.0f; fog = 0.35f; wind = 2.0f; break;
        case Weather::Fog: cloud = 0.6f; rain = 0; fog = 1.0f; wind = 0.2f; break;
        default: cloud = 0.3f; rain = 0; fog = 0; wind = 0.5f;
    }
}

void Environment::setWeather(Weather w, bool instant) {
    target = weather = w;
    if (instant) {
        weatherTargets(w, cloud, rain, fog, wind);
        wet = rain > 0 ? 1.f : 0.f;
    }
}

void Environment::update(float dt, Rng& rng) {
    float dh = dt * minutesPerSecond / 60.f;
    hours += dh;
    if (hours >= 24.f) { hours -= 24.f; day++; }
    if (!lockWeather) {
        nextWeatherChange -= dh;
        if (nextWeatherChange <= 0) {
            float r = rng.f();
            Weather n = r < 0.45f ? Weather::Clear : r < 0.65f ? Weather::Cloudy : r < 0.82f ? Weather::Rain : r < 0.92f ? Weather::Storm : Weather::Fog;
            target = n;
            nextWeatherChange = rng.range(4.f, 10.f);
        }
    }
    weather = target;
    float tc, tr, tf, tw;
    weatherTargets(target, tc, tr, tf, tw);
    float k = 1.f - std::exp(-dt * 0.05f);
    cloud = lerpf(cloud, tc, k); rain = lerpf(rain, tr, k); fog = lerpf(fog, tf, k); wind = lerpf(wind, tw, k);
    if (rain > 0.05f) wet = std::min(1.f, wet + dt * 0.02f * rain * 3.f);
    else wet = std::max(0.f, wet - dt * (night() > 0.5f ? 0.002f : 0.006f));
    thunderJustStruck = false;
    lightning = std::max(0.f, lightning - dt * 4.f);
    if (target == Weather::Storm && rain > 0.6f) {
        thunderTimer -= dt;
        if (thunderTimer <= 0) {
            lightning = 1.f;
            thunderJustStruck = true;
            thunderTimer = rng.range(6.f, 18.f);
        }
    }
}

Vec3 Environment::sunDir() const {
    float a = (hours - 6.f) / 12.f * PI;  // 0 at 6:00 (east), PI at 18:00 (west)
    // Sun rises over the ocean (east = +X) and sets inland (west = -X), slightly to the south.
    return normalize(Vec3(std::cos(a), std::sin(a), -0.35f));
}
Vec3 Environment::moonDir() const {
    Vec3 s = sunDir();
    return normalize(Vec3(-s.x, std::fabs(s.y) * 0.8f + 0.25f, 0.3f));
}
float Environment::night() const {
    float e = sunDir().y;
    return 1.f - smoothstepf(-0.12f, 0.12f, e);
}

void Environment::fillFrame(FrameParams& fp) const {
    Vec3 sd = sunDir();
    float e = sd.y;
    float n = night();
    float sunset = clampf(1.f - std::fabs(e) / 0.32f, 0.f, 1.f);  // golden/pink hour
    float overcast = clampf(cloud * 0.8f + rain * 0.4f, 0.f, 1.f);

    Vec3 daySun(1.0f, 0.94f, 0.86f), duskSun(1.25f, 0.55f, 0.32f);
    Vec3 sunCol = lerp(daySun, duskSun, sunset) * (2.5f * (1.f - overcast * 0.7f));
    Vec3 daySkyTop(0.10f, 0.28f, 0.72f), daySkyHor(0.42f, 0.60f, 0.86f);
    Vec3 duskTop(0.24f, 0.22f, 0.50f), duskHor(1.15f, 0.55f, 0.55f);
    Vec3 nightTop(0.006f, 0.010f, 0.030f), nightHor(0.07f, 0.045f, 0.11f);
    Vec3 greyTop(0.32f, 0.34f, 0.38f), greyHor(0.48f, 0.50f, 0.52f);

    Vec3 top = lerp(daySkyTop, duskTop, sunset), hor = lerp(daySkyHor, duskHor, sunset);
    top = lerp(top, greyTop * (1.f - n * 0.9f), overcast * 0.85f);
    hor = lerp(hor, greyHor * (1.f - n * 0.9f), overcast * 0.85f);
    top = lerp(top, nightTop, n); hor = lerp(hor, nightHor * (1.f + overcast * 0.6f), n);

    Vec3 moonCol(0.16f, 0.2f, 0.32f);
    bool moonLight = e < 0.0f;
    fp.sunDir = moonLight ? moonDir() : sd;
    fp.sunColor = moonLight ? moonCol * (1.f - overcast * 0.8f) * smoothstepf(0.f, 0.15f, -e) : sunCol * smoothstepf(-0.02f, 0.06f, e);
    fp.moonDir = moonDir();
    fp.skyTop = top; fp.skyHorizon = hor;
    fp.ambSky = lerp(top * 0.45f + hor * 0.3f, Vec3(0.05f, 0.055f, 0.09f), n);
    fp.ambGround = lerp(Vec3(0.12f, 0.11f, 0.09f), Vec3(0.03f, 0.025f, 0.03f), n);
    float fogAmt = 0.0007f + fog * 0.0075f + rain * 0.0016f;
    fp.fogDensity = fogAmt;
    fp.fogColor = lerp(hor * 0.95f, greyHor * (1.f - n * 0.92f), clampf(fog + rain * 0.5f, 0.f, 1.f) * 0.8f);
    fp.night = n;
    fp.wet = wet;
    fp.cloudCover = clampf(cloud, 0.f, 1.f);
    fp.lightning = lightning;
    fp.wind = wind;
    fp.exposure = lerpf(0.72f, 1.5f, n) * (1.f + overcast * 0.3f);
    fp.saturation = lerpf(1.08f, 0.9f, overcast);
}

}  // namespace tw
