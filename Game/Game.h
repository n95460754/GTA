// Top-level game: owns platform, renderer, audio and the World; runs the fixed-step loop.
#pragma once
#include "World.h"
#include "../Platform/Platform.h"
#include "../Engine/Render/Renderer.h"
#include "../Audio/Audio.h"
#include "../UI/Hud.h"
#include <string>
#include <memory>

namespace tw {

// Abstract input actions, mapped from keyboard/mouse and gamepad.
struct Controls {
    float moveX = 0, moveY = 0, lookX = 0, lookY = 0;
    float padLookX = 0, padLookY = 0;  // right stick after deadzone + response curve (-1..1)
    bool gamepad = false, back = false, cinematic = false;
    float throttle = 0, brake = 0, steer = 0, lift = 0;
    bool sprint = false, jump = false, enterExit = false, interact = false, fire = false, firePressed = false, aim = false;
    bool handbrake = false, horn = false, camToggle = false, radio = false, map = false, pause = false, taxi = false;
    bool quickSave = false, quickLoad = false, stats = false;
    bool menuUp = false, menuDown = false, menuLeft = false, menuRight = false, menuSelect = false;
};

struct LaunchOptions {
    std::string screenshot;   // write a PNG after `frames` frames and quit
    int frames = 240;
    float hours = -1;         // override time of day
    int weather = -1;
    std::string scene;        // camera/scene preset for screenshots
    int selftestSeconds = 0;  // headless simulation self-test
    bool noAudio = false;
    int profile = -1;
    bool legacy = false;
    int width = 0, height = 0;
    bool fullscreen = false;
    uint32_t seed = 1337;
    bool skipTitle = false;
    bool noTextures = false;
    bool gles = false;    // force OpenGL ES 3 (default on Android)
    bool touch = false;
    bool mobile = false;  // desktop preview of the phone build: --mobile (GLES 3 + touch + phone preset)   // on-screen touch controls (default on Android)
};

class Game {
public:
    int run(const LaunchOptions& opt);

    // Exposed for the headless self-test and unit tests.
    void initWorld(uint32_t seed, int detail);
    void updateSimulation(float dt, const Controls& c);
    World world;

private:
    bool initPlatform(const LaunchOptions& opt);
public:
    static Controls mapControls(const InputState& in, float& stickLatch);
private:
    Controls readControls(const InputState& in);
    void controllerFeedback(float prevHealth);
    void updatePlayerOnFoot(float dt, const Controls& c);
    void updatePlayerVehicle(float dt, const Controls& c);
    void tryEnterExit();
    void shoot();
    void interactions(const Controls& c);
    void updateCamera(float dt, const Controls& c);
    void handleLifeState(float dt);
    void manageAmbientVehicles();
    void buildFrame(FrameParams& fp, std::vector<BoxInstance>& dyn);
    void applyScene(const LaunchOptions& opt);
    void respawnAt(const Vec3& p);
    bool writePNG(const std::string& path, int w, int h, const std::vector<uint8_t>& rgb);
    std::string savePath() const;
    void doSave();
    void doLoad();
    int selfTest(int seconds);
    void rebuildMenu();
    void menuInput(const Controls& c, const std::string& settingsPath);
    void adjustSetting(const std::string& label, int dir, const std::string& settingsPath);
    void newGame();
    bool saveExists() const;
    Screen settingsReturn_ = Screen::Title;

    std::unique_ptr<Platform> platform_;
    std::unique_ptr<Renderer> renderer_;
    Audio audio_;
    Hud hud_;
    UI2D ui_;
    InputState input_;
    TouchControls touch_;
    HudContext hudCtx_;
    Screen screen_ = Screen::Title;
    std::string userPath_;
    float camLookTimer_ = 0;
    float stickLatch_ = 0;
    float rumbleHealth_ = 100;
    float footstepTimer_ = 0;
    float dynScale_ = 1.f;
    std::vector<int> spotState_;
    std::vector<BoxInstance> dyn_;
    int heliId_ = -1, boatId_ = -1;
    bool quit_ = false;
    float frameAvg_ = 16.f;
    float saveStatusTimer_ = 0;
    float crimeShotCooldown_ = 0;
};

}  // namespace tw
