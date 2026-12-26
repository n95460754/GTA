#pragma once
#include "UI2D.h"
#include "TouchControls.h"
#include "../Game/World.h"
#include <string>
#include <vector>

namespace tw {

enum class Screen { Title, Playing, Paused, Map, Settings, Credits, Intro };

struct HudContext {
    Screen screen = Screen::Playing;
    int menuIndex = 0;
    bool showStats = false, showControls = false;
    float fps = 0, frameMs = 0;
    const char* rendererName = "";
    RenderStats stats;
    Mat4 viewProj;
    int width = 1280, height = 720;
    float renderScale = 1;
    std::string saveStatus;
    float titleTime = 0;
    bool gamepad = false;   // show controller button prompts
    std::string menuTitle;
    std::vector<std::pair<std::string, std::string>> items;  // label, value
    float introTime = 0;
    const TouchControls* touch = nullptr;
};

class Hud {
public:
    void draw(World& w, UI2D& ui, const HudContext& ctx);
    static const std::vector<std::string>& menuItems();

private:
    void drawControls(UI2D& ui, const HudContext& ctx, float s);
    void drawMenu(UI2D& ui, const HudContext& ctx, float s, float top);
    void drawMinimap(World& w, UI2D& ui, float x, float y, float size, float scale);
    void drawBigMap(World& w, UI2D& ui, const HudContext& ctx);
    void drawWorldText(World& w, UI2D& ui, const HudContext& ctx, float s);
    bool project(const HudContext& ctx, const Vec3& p, float& sx, float& sy) const;
    std::vector<Vec4> mapCache_;
    int mapRes_ = 0;
};

}  // namespace tw
