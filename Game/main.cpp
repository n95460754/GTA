// Entry point: parses command-line options and runs the game.
#include "Game.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <algorithm>
#include <SDL.h>

static void usage() {
    std::printf(
        "Next Gen Open World - Solmar Bay prototype\n"
        "  --profile=ultra|high|medium|low|legacy   quality profile\n"
        "  --legacy                                  force the OpenGL 1.1 fixed-function renderer\n"
        "  --width=N --height=N --fullscreen         window\n"
        "  --time=HOURS --weather=clear|cloudy|rain|storm|fog\n"
        "  --play                                    skip the title screen\n"
        "  --no-audio                                disable audio\n"
        "  --seed=N                                  world seed (default 1337)\n"
        "  --screenshot=FILE.png --frames=N --scene=NAME   render N frames, save a PNG, quit\n"
        "      scenes: street, drive, chase, downtown, penthouse, beach, heli, port, clean\n"
        "  --selftest[=SECONDS]                      headless simulation test (no window)\n");
}

int main(int argc, char** argv) {
    tw::LaunchOptions o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto val = [&](const char* key) -> const char* {
            size_t n = std::strlen(key);
            return a.compare(0, n, key) == 0 ? a.c_str() + n : nullptr;
        };
        const char* v;
        if (a == "--help" || a == "-h") { usage(); return 0; }
        else if ((v = val("--profile="))) {
            std::string p = v;
            o.profile = p == "ultra" ? 0 : p == "high" ? 1 : p == "medium" ? 2 : p == "low" ? 3 : p == "legacy" ? 4 : -1;
            if (o.profile == 4) o.legacy = true;
        } else if (a == "--legacy") o.legacy = true;
        else if ((v = val("--width="))) o.width = std::atoi(v);
        else if ((v = val("--height="))) o.height = std::atoi(v);
        else if (a == "--fullscreen") o.fullscreen = true;
        else if ((v = val("--time="))) o.hours = (float)std::atof(v);
        else if ((v = val("--weather="))) {
            std::string w = v;
            o.weather = w == "clear" ? 0 : w == "cloudy" ? 1 : w == "rain" ? 2 : w == "storm" ? 3 : w == "fog" ? 4 : -1;
        } else if (a == "--play") o.skipTitle = true;
        else if (a == "--no-textures") o.noTextures = true;
        else if (a == "--gles") o.gles = true;
        else if (a == "--touch") o.touch = true;
        else if (a == "--mobile") { o.mobile = true; o.gles = true; o.touch = true; }
        else if (a == "--no-audio") o.noAudio = true;
        else if ((v = val("--seed="))) o.seed = (uint32_t)std::strtoul(v, nullptr, 10);
        else if ((v = val("--screenshot="))) o.screenshot = v;
        else if ((v = val("--frames="))) o.frames = std::atoi(v);
        else if ((v = val("--scene="))) o.scene = v;
        else if (a == "--selftest") o.selftestSeconds = 150;
        else if ((v = val("--selftest="))) o.selftestSeconds = std::max(1, std::atoi(v));
        else { std::fprintf(stderr, "Unknown option: %s\n", a.c_str()); usage(); return 2; }
    }
    tw::Game game;
    return game.run(o);
}
