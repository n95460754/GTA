// Performance profiles and user settings (persisted to settings.ini).
#pragma once
#include <string>

namespace tw {

enum class QualityProfile : int { Ultra = 0, High, Medium, Low, Legacy, Count };
const char* profileName(QualityProfile p);

struct Settings {
    QualityProfile profile = QualityProfile::High;
    // Derived from profile (see applyProfile), may be overridden individually.
    float drawDistance = 1000, lodDistance = 380;
    bool shadows = true;
    int shadowRes = 2048;
    bool bloom = true;
    float renderScale = 1.0f;
    bool dynamicResolution = true;
    float targetFrameMs = 16.7f;
    int maxTraffic = 40, maxPeds = 55, maxLights = 24;
    int worldDetail = 2;
    bool legacyRenderer = false;
    bool textures = true, ssao = true;
    float meshDistance = 110.f;
    bool ssr = true;
    float motionBlur = 0.6f;
    // User preferences
    float mouseSensitivity = 1.0f;
    bool invertY = false;
    float masterVolume = 0.8f, musicVolume = 0.6f, sfxVolume = 0.9f;
    bool fullscreen = false;
    int width = 1280, height = 720;
    bool vsync = true;
    bool vibration = true;

    void applyProfile(QualityProfile p);
    // Phones/tablets: the full High look (reflections, shadows, bloom, AO, motion blur), with resolution
    // and crowd sizes tuned for mobile GPUs. Dynamic resolution keeps it smooth on slower phones.
    void applyMobilePreset();
    bool load(const std::string& path);
    bool save(const std::string& path) const;
};

}  // namespace tw
