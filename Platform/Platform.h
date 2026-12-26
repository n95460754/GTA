// Platform abstraction. The game never includes SDL/Win32 headers directly.
// Implementations: PlatformSDL.cpp (Windows 7+/Linux), a raw Win32 backend is planned
// for the retro edition (see Compatibility/RETRO_EDITION.md).
#pragma once
#include <string>
#include <functional>
#include <cstdint>

namespace tw {

enum class Key : int {
    Unknown = 0, W, A, S, D, Q, E, F, R, T, C, V, M, H, G, B, N, X, Z, Space, LShift, LCtrl, Tab, Escape, Enter,
    Up, Down, Left, Right, F1, F2, F3, F5, F9, F10, F12, Num1, Num2, Num3, Num4, Num5, Count
};

enum class PadButton : int { A = 0, B, X, Y, LB, RB, Back, Start, LStick, RStick, DUp, DDown, DLeft, DRight, Count };

struct InputState {
    bool down[(int)Key::Count] = {};
    bool pressed[(int)Key::Count] = {};
    float mouseDX = 0, mouseDY = 0;
    bool mouseLeft = false, mouseRight = false, mouseLeftPressed = false;
    float wheel = 0;
    // Gamepad (first connected controller).
    bool padConnected = false;
    float padLX = 0, padLY = 0, padRX = 0, padRY = 0, padLT = 0, padRT = 0;
    bool padDown[(int)PadButton::Count] = {};
    bool padPressed[(int)PadButton::Count] = {};
    bool quitRequested = false;
    bool usingGamepad = false;   // last input came from a controller (drives on-screen prompts)
    std::string padName;
    bool focusLost = false;

    bool isDown(Key k) const { return down[(int)k]; }
    bool wasPressed(Key k) const { return pressed[(int)k]; }
    bool padWasPressed(PadButton b) const { return padPressed[(int)b]; }
    void beginFrame() {
        for (bool& p : pressed) p = false;
        for (bool& p : padPressed) p = false;
        mouseDX = mouseDY = 0; wheel = 0; mouseLeftPressed = false; focusLost = false;
    }
};

enum class GraphicsApi { OpenGL33Core, OpenGLLegacy11, None };

struct WindowConfig {
    int width = 1280, height = 720;
    bool fullscreen = false;
    bool vsync = true;
    bool hidden = false;  // for automated screenshot capture
    GraphicsApi api = GraphicsApi::OpenGL33Core;
    std::string title = "Next Gen Open World";
};

using AudioCallback = std::function<void(float* stereoOut, int frames)>;

class Platform {
public:
    virtual ~Platform() = default;
    virtual bool init(const WindowConfig& cfg) = 0;
    virtual void shutdown() = 0;
    virtual void pollEvents(InputState& in) = 0;
    virtual void swapBuffers() = 0;
    virtual double timeSeconds() const = 0;
    virtual void drawableSize(int& w, int& h) const = 0;
    virtual void setMouseCaptured(bool captured) = 0;
    virtual void* glGetProc(const char* name) = 0;
    virtual std::string userDataPath() const = 0;  // writable dir, ends with '/'
    virtual std::string basePath() const = 0;      // directory of the executable, ends with '/'
    virtual bool startAudio(int sampleRate, AudioCallback cb) = 0;
    virtual void stopAudio() = 0;
    virtual void lockAudio() = 0;
    virtual void unlockAudio() = 0;
    virtual GraphicsApi actualApi() const = 0;
    virtual void setFullscreen(bool fs) = 0;
    // Controller vibration: low/high frequency motor strength 0..1 for `ms` milliseconds.
    virtual void rumble(float low, float high, int ms) = 0;
};

Platform* createPlatform();  // factory implemented by the active backend

}  // namespace tw
