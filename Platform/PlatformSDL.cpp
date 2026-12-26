// SDL2 platform backend: windowing, GL context, input, gamepad, audio.
#include "Platform.h"
#include <SDL.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <vector>
#if defined(__ANDROID__)
#include <sys/stat.h>
#endif

namespace tw {

static Key mapScancode(SDL_Scancode sc) {
    switch (sc) {
        case SDL_SCANCODE_W: return Key::W; case SDL_SCANCODE_A: return Key::A; case SDL_SCANCODE_S: return Key::S;
        case SDL_SCANCODE_D: return Key::D; case SDL_SCANCODE_Q: return Key::Q; case SDL_SCANCODE_E: return Key::E;
        case SDL_SCANCODE_F: return Key::F; case SDL_SCANCODE_R: return Key::R; case SDL_SCANCODE_T: return Key::T;
        case SDL_SCANCODE_C: return Key::C; case SDL_SCANCODE_V: return Key::V; case SDL_SCANCODE_M: return Key::M;
        case SDL_SCANCODE_H: return Key::H; case SDL_SCANCODE_G: return Key::G; case SDL_SCANCODE_B: return Key::B;
        case SDL_SCANCODE_N: return Key::N; case SDL_SCANCODE_X: return Key::X; case SDL_SCANCODE_Z: return Key::Z;
        case SDL_SCANCODE_SPACE: return Key::Space; case SDL_SCANCODE_LSHIFT: return Key::LShift;
        case SDL_SCANCODE_LCTRL: return Key::LCtrl; case SDL_SCANCODE_TAB: return Key::Tab;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_AC_BACK: return Key::Escape; case SDL_SCANCODE_RETURN: return Key::Enter;
        case SDL_SCANCODE_UP: return Key::Up; case SDL_SCANCODE_DOWN: return Key::Down;
        case SDL_SCANCODE_LEFT: return Key::Left; case SDL_SCANCODE_RIGHT: return Key::Right;
        case SDL_SCANCODE_F1: return Key::F1; case SDL_SCANCODE_F2: return Key::F2; case SDL_SCANCODE_F3: return Key::F3;
        case SDL_SCANCODE_F5: return Key::F5; case SDL_SCANCODE_F9: return Key::F9; case SDL_SCANCODE_F10: return Key::F10;
        case SDL_SCANCODE_F12: return Key::F12;
        case SDL_SCANCODE_1: return Key::Num1; case SDL_SCANCODE_2: return Key::Num2; case SDL_SCANCODE_3: return Key::Num3;
        case SDL_SCANCODE_4: return Key::Num4; case SDL_SCANCODE_5: return Key::Num5;
        default: return Key::Unknown;
    }
}

static int mapPadButton(Uint8 b) {
    switch (b) {
        case SDL_CONTROLLER_BUTTON_A: return (int)PadButton::A; case SDL_CONTROLLER_BUTTON_B: return (int)PadButton::B;
        case SDL_CONTROLLER_BUTTON_X: return (int)PadButton::X; case SDL_CONTROLLER_BUTTON_Y: return (int)PadButton::Y;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return (int)PadButton::LB;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return (int)PadButton::RB;
        case SDL_CONTROLLER_BUTTON_BACK: return (int)PadButton::Back; case SDL_CONTROLLER_BUTTON_START: return (int)PadButton::Start;
        case SDL_CONTROLLER_BUTTON_LEFTSTICK: return (int)PadButton::LStick;
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return (int)PadButton::RStick;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return (int)PadButton::DUp; case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return (int)PadButton::DDown;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return (int)PadButton::DLeft; case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return (int)PadButton::DRight;
        default: return -1;
    }
}

class PlatformSDL final : public Platform {
public:
    bool init(const WindowConfig& cfg) override {
        Uint32 flags = SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER;
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
        if (SDL_Init(flags) != 0) { std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError()); return false; }
        if (cfg.api == GraphicsApi::None) { api_ = GraphicsApi::None; return true; }
        api_ = cfg.api;
        if (api_ == GraphicsApi::GLES3) {  // phones / tablets (and desktop testing with --gles)
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        } else if (api_ == GraphicsApi::OpenGL33Core) {
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        } else {
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 1);
            SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        }
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        Uint32 wflags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
        if (cfg.fullscreen) wflags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
        if (cfg.hidden) wflags |= SDL_WINDOW_HIDDEN;
        window_ = SDL_CreateWindow(cfg.title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, cfg.width, cfg.height, wflags);
        if (!window_ && api_ == GraphicsApi::OpenGL33Core) {
            std::fprintf(stderr, "GL 3.3 window failed (%s), falling back to legacy GL\n", SDL_GetError());
            SDL_GL_ResetAttributes();
            SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
            api_ = GraphicsApi::OpenGLLegacy11;
            window_ = SDL_CreateWindow(cfg.title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, cfg.width, cfg.height, wflags);
        }
        if (!window_) { std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError()); return false; }
        ctx_ = SDL_GL_CreateContext(window_);
        if (!ctx_ && api_ == GraphicsApi::OpenGL33Core) {
            std::fprintf(stderr, "GL 3.3 core context unavailable (%s), falling back to legacy GL 1.1\n", SDL_GetError());
            SDL_GL_ResetAttributes();
            SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
            api_ = GraphicsApi::OpenGLLegacy11;
            ctx_ = SDL_GL_CreateContext(window_);
        }
        if (!ctx_) { std::fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError()); return false; }
        SDL_GL_SetSwapInterval(cfg.vsync ? 1 : 0);
        for (int i = 0; i < SDL_NumJoysticks(); i++)
            if (SDL_IsGameController(i)) { pad_ = SDL_GameControllerOpen(i); break; }
        return true;
    }
    void shutdown() override {
        stopAudio();
        if (pad_) SDL_GameControllerClose(pad_);
        if (ctx_) SDL_GL_DeleteContext(ctx_);
        if (window_) SDL_DestroyWindow(window_);
        SDL_Quit();
    }
    void pollEvents(InputState& in) override {
        in.beginFrame();
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
                case SDL_QUIT: in.quitRequested = true; break;
                case SDL_KEYDOWN: {
                    in.usingGamepad = false;
                    Key k = mapScancode(e.key.keysym.scancode);
                    if (k != Key::Unknown) { if (!e.key.repeat) in.pressed[(int)k] = true; in.down[(int)k] = true; }
                } break;
                case SDL_KEYUP: { Key k = mapScancode(e.key.keysym.scancode); if (k != Key::Unknown) in.down[(int)k] = false; } break;
                case SDL_FINGERDOWN: case SDL_FINGERMOTION: case SDL_FINGERUP: {
                    in.usingTouch = true; in.usingGamepad = false;
                    TouchPoint* slot = nullptr;
                    for (TouchPoint& t : in.touches) if (t.active && t.id == (long long)e.tfinger.fingerId) slot = &t;
                    if (!slot && e.type == SDL_FINGERDOWN)
                        for (TouchPoint& t : in.touches) if (!t.active) { slot = &t; break; }
                    if (!slot) break;
                    if (e.type == SDL_FINGERDOWN) { *slot = TouchPoint(); slot->id = (long long)e.tfinger.fingerId; slot->active = slot->began = true; slot->startX = e.tfinger.x; slot->startY = e.tfinger.y; }
                    if (e.type == SDL_FINGERMOTION) { slot->dx += e.tfinger.dx; slot->dy += e.tfinger.dy; }
                    slot->x = e.tfinger.x; slot->y = e.tfinger.y;
                    if (e.type == SDL_FINGERUP) slot->ended = true;
                } break;
                case SDL_MOUSEMOTION:
                    if (e.motion.which == SDL_TOUCH_MOUSEID) break; if (std::abs(e.motion.xrel) + std::abs(e.motion.yrel) > 2) in.usingGamepad = false; in.mouseDX += (float)e.motion.xrel; in.mouseDY += (float)e.motion.yrel; break;
                case SDL_MOUSEBUTTONDOWN:
                    if (e.button.button == SDL_BUTTON_LEFT) { in.mouseLeft = true; in.mouseLeftPressed = true; }
                    if (e.button.button == SDL_BUTTON_RIGHT) in.mouseRight = true;
                    break;
                case SDL_MOUSEBUTTONUP:
                    if (e.button.button == SDL_BUTTON_LEFT) in.mouseLeft = false;
                    if (e.button.button == SDL_BUTTON_RIGHT) in.mouseRight = false;
                    break;
                case SDL_MOUSEWHEEL: in.wheel += (float)e.wheel.y; break;
                case SDL_CONTROLLERDEVICEADDED: if (!pad_) pad_ = SDL_GameControllerOpen(e.cdevice.which); break;
                case SDL_CONTROLLERDEVICEREMOVED:
                    if (pad_ && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad_))) { SDL_GameControllerClose(pad_); pad_ = nullptr; }
                    break;
                case SDL_CONTROLLERBUTTONDOWN: { in.usingGamepad = true; int b = mapPadButton(e.cbutton.button); if (b >= 0) { in.padPressed[b] = true; in.padDown[b] = true; } } break;
                case SDL_CONTROLLERBUTTONUP: { int b = mapPadButton(e.cbutton.button); if (b >= 0) in.padDown[b] = false; } break;
                case SDL_WINDOWEVENT:
                    if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                        in.focusLost = true;
                        for (bool& d : in.down) d = false;
                    }
                    break;
                default: break;
            }
        }
        in.padConnected = pad_ != nullptr;
        if (pad_) {
            auto ax = [&](SDL_GameControllerAxis a) {
                float v = SDL_GameControllerGetAxis(pad_, a) / 32767.f;
                return (v > -0.15f && v < 0.15f) ? 0.f : v;
            };
            in.padLX = ax(SDL_CONTROLLER_AXIS_LEFTX); in.padLY = ax(SDL_CONTROLLER_AXIS_LEFTY);
            in.padRX = ax(SDL_CONTROLLER_AXIS_RIGHTX); in.padRY = ax(SDL_CONTROLLER_AXIS_RIGHTY);
            in.padLT = ax(SDL_CONTROLLER_AXIS_TRIGGERLEFT); in.padRT = ax(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
            if (std::fabs(in.padLX) + std::fabs(in.padLY) + std::fabs(in.padRX) + std::fabs(in.padRY) + in.padLT + in.padRT > 0.3f) in.usingGamepad = true;
            const char* nm = SDL_GameControllerName(pad_);
            in.padName = nm ? nm : "Controller";
        }
    }
    void swapBuffers() override { if (window_) SDL_GL_SwapWindow(window_); }
    double timeSeconds() const override { return SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }
    void drawableSize(int& w, int& h) const override {
        if (window_) SDL_GL_GetDrawableSize(window_, &w, &h); else { w = 1280; h = 720; }
    }
    void setMouseCaptured(bool c) override { if (window_) SDL_SetRelativeMouseMode(c ? SDL_TRUE : SDL_FALSE); }
    void* glGetProc(const char* name) override { return SDL_GL_GetProcAddress(name); }
    std::string userDataPath() const override {
        char* p = SDL_GetPrefPath("NextGenOpenWorld", "SolmarBay");  // old name kept so existing saves are found
        std::string s = p ? p : "./";
        if (p) SDL_free(p);
        return s;
    }
#if defined(__ANDROID__)
    // Android: assets live inside the APK. On first launch (or after an update) copy them to internal
    // storage so the renderer can open them as regular files; asset_list.txt names every file.
    std::string basePath() const override {
        const char* internal = SDL_AndroidGetInternalStoragePath();
        std::string root = std::string(internal ? internal : ".") + "/";
        std::string marker = root + "Assets/.extracted_v7";
        if (FILE* f = std::fopen(marker.c_str(), "rb")) { std::fclose(f); return root; }
        SDL_RWops* list = SDL_RWFromFile("asset_list.txt", "rb");
        if (!list) return root;
        std::string names((size_t)SDL_RWsize(list), '\0');
        SDL_RWread(list, &names[0], 1, names.size());
        SDL_RWclose(list);
        size_t pos = 0;
        while (pos < names.size()) {
            size_t e = names.find('\n', pos);
            std::string rel = names.substr(pos, e == std::string::npos ? std::string::npos : e - pos);
            pos = e == std::string::npos ? names.size() : e + 1;
            if (rel.empty()) continue;
            SDL_RWops* in = SDL_RWFromFile(rel.c_str(), "rb");
            if (!in) continue;
            std::vector<char> data((size_t)SDL_RWsize(in));
            if (!data.empty()) SDL_RWread(in, data.data(), 1, data.size());
            SDL_RWclose(in);
            std::string out = root + rel;
            for (size_t k = root.size(); k < out.size(); k++)
                if (out[k] == '/') { out[k] = 0; mkdir(out.c_str(), 0755); out[k] = '/'; }
            if (FILE* f = std::fopen(out.c_str(), "wb")) { std::fwrite(data.data(), 1, data.size(), f); std::fclose(f); }
        }
        if (FILE* f = std::fopen(marker.c_str(), "wb")) std::fclose(f);
        return root;
    }
#else
    std::string basePath() const override {
        char* p = SDL_GetBasePath();
        std::string s = p ? p : "./";
        if (p) SDL_free(p);
        return s;
    }
#endif
    bool startAudio(int sampleRate, AudioCallback cb) override {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { std::fprintf(stderr, "Audio init failed: %s\n", SDL_GetError()); return false; }
        cb_ = std::move(cb);
        SDL_AudioSpec want{}, have{};
        want.freq = sampleRate; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 1024;
        want.callback = &PlatformSDL::audioThunk; want.userdata = this;
        dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (!dev_) { std::fprintf(stderr, "No audio device: %s\n", SDL_GetError()); return false; }
        SDL_PauseAudioDevice(dev_, 0);
        return true;
    }
    void stopAudio() override { if (dev_) { SDL_CloseAudioDevice(dev_); dev_ = 0; } }
    void lockAudio() override { if (dev_) SDL_LockAudioDevice(dev_); }
    void unlockAudio() override { if (dev_) SDL_UnlockAudioDevice(dev_); }
    GraphicsApi actualApi() const override { return api_; }
    void rumble(float low, float high, int ms) override {
        if (pad_) SDL_GameControllerRumble(pad_, (Uint16)(clampf01(low) * 65535.f), (Uint16)(clampf01(high) * 65535.f), (Uint32)ms);
    }
    static float clampf01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
    void setFullscreen(bool fs) override { if (window_) SDL_SetWindowFullscreen(window_, fs ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); }

private:
    static void audioThunk(void* ud, Uint8* stream, int len) {
        auto* self = static_cast<PlatformSDL*>(ud);
        int frames = len / (int)(sizeof(float) * 2);
        if (self->cb_) self->cb_(reinterpret_cast<float*>(stream), frames);
        else std::memset(stream, 0, len);
    }
    SDL_Window* window_ = nullptr;
    SDL_GLContext ctx_ = nullptr;
    SDL_GameController* pad_ = nullptr;
    SDL_AudioDeviceID dev_ = 0;
    AudioCallback cb_;
    GraphicsApi api_ = GraphicsApi::OpenGL33Core;
};

Platform* createPlatform() { return new PlatformSDL(); }

}  // namespace tw
