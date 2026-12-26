#include "Settings.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <fstream>
#include <sstream>

namespace tw {

const char* profileName(QualityProfile p) {
    switch (p) {
        case QualityProfile::Ultra: return "ULTRA"; case QualityProfile::High: return "HIGH"; case QualityProfile::Medium: return "MEDIUM";
        case QualityProfile::Low: return "LOW"; case QualityProfile::Legacy: return "LEGACY"; default: return "?";
    }
}

void Settings::applyProfile(QualityProfile p) {
    profile = p;
    legacyRenderer = false;
    dynamicResolution = true;
    textures = true;
    ssao = p == QualityProfile::Ultra || p == QualityProfile::High || p == QualityProfile::Medium;
    ssr = p == QualityProfile::Ultra || p == QualityProfile::High;
    motionBlur = p == QualityProfile::Ultra ? 0.8f : p == QualityProfile::High ? 0.6f : 0.f;
    switch (p) {
        case QualityProfile::Ultra:
            meshDistance = 170.f;
            drawDistance = 1500; lodDistance = 650; shadows = true; shadowRes = 4096; bloom = true; renderScale = 1.0f;
            maxTraffic = 60; maxPeds = 80; maxLights = 32; worldDetail = 3; break;
        case QualityProfile::High:
            meshDistance = 120.f;
            drawDistance = 1100; lodDistance = 420; shadows = true; shadowRes = 2048; bloom = true; renderScale = 1.0f;
            maxTraffic = 45; maxPeds = 60; maxLights = 24; worldDetail = 2; break;
        case QualityProfile::Medium:
            meshDistance = 90.f;
            drawDistance = 750; lodDistance = 300; shadows = true; shadowRes = 1536; bloom = true; renderScale = 0.85f;
            maxTraffic = 30; maxPeds = 40; maxLights = 16; worldDetail = 2; break;
        case QualityProfile::Low:
            meshDistance = 60.f;
            drawDistance = 480; lodDistance = 200; shadows = false; shadowRes = 1024; bloom = false; renderScale = 0.7f;
            maxTraffic = 18; maxPeds = 24; maxLights = 8; worldDetail = 1; break;
        case QualityProfile::Legacy:
            meshDistance = 50.f;
            drawDistance = 380; lodDistance = 150; shadows = false; shadowRes = 512; bloom = false; renderScale = 1.0f;
            maxTraffic = 10; maxPeds = 12; maxLights = 0; worldDetail = 0; legacyRenderer = true; textures = false; dynamicResolution = false; break;
        default: break;
    }
}

bool Settings::load(const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos || line[0] == '#') continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        float fv = (float)std::atof(v.c_str());
        if (k == "profile") applyProfile((QualityProfile)std::max(0, std::min(4, (int)fv)));
        else if (k == "mouse_sensitivity") mouseSensitivity = fv;
        else if (k == "invert_y") invertY = fv != 0;
        else if (k == "master_volume") masterVolume = fv;
        else if (k == "music_volume") musicVolume = fv;
        else if (k == "sfx_volume") sfxVolume = fv;
        else if (k == "fullscreen") fullscreen = fv != 0;
        else if (k == "width") width = (int)fv;
        else if (k == "height") height = (int)fv;
        else if (k == "vsync") vsync = fv != 0;
        else if (k == "vibration") vibration = fv != 0;
        else if (k == "dynamic_resolution") dynamicResolution = fv != 0;
    }
    return true;
}

bool Settings::save(const std::string& path) const {
    std::ofstream f(path);
    if (!f) return false;
    f << "# Next Gen Open World settings\n";
    f << "profile=" << (int)profile << "\n";
    f << "mouse_sensitivity=" << mouseSensitivity << "\n";
    f << "invert_y=" << (invertY ? 1 : 0) << "\n";
    f << "master_volume=" << masterVolume << "\n";
    f << "music_volume=" << musicVolume << "\n";
    f << "sfx_volume=" << sfxVolume << "\n";
    f << "fullscreen=" << (fullscreen ? 1 : 0) << "\n";
    f << "width=" << width << "\nheight=" << height << "\n";
    f << "vsync=" << (vsync ? 1 : 0) << "\n";
    f << "vibration=" << (vibration ? 1 : 0) << "\n";
    f << "dynamic_resolution=" << (dynamicResolution ? 1 : 0) << "\n";
    return true;
}

void Settings::applyMobilePreset() {
    applyProfile(QualityProfile::High);
    renderScale = 0.75f;      // phone screens are very dense: 75% still looks sharp, the HUD stays full-res
    dynamicResolution = true; // drops to ~55% on slow phones instead of stuttering
    targetFrameMs = 33.3f;    // steady 30 fps target, kinder to battery and heat
    shadowRes = 2048;
    meshDistance = 90.f;
    drawDistance = 900; lodDistance = 320;
    maxTraffic = 32; maxPeds = 40; maxLights = 16;
}

}  // namespace tw
