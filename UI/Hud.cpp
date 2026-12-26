#include "Hud.h"
#include "../Audio/Audio.h"
#include <cstdio>
#include <algorithm>

namespace tw {

static const Vec4 kWhite(1, 1, 1, 1), kGold(1.f, 0.8f, 0.25f, 1), kGreen(0.45f, 0.95f, 0.5f, 1), kRed(1.f, 0.3f, 0.3f, 1);
static const Vec4 kPanel(0.02f, 0.03f, 0.06f, 0.6f), kCyan(0.35f, 0.9f, 1.f, 1), kPink(1.f, 0.4f, 0.75f, 1);

const std::vector<std::string>& Hud::menuItems() {
    static const std::vector<std::string> items = {"RESUME", "QUALITY", "SAVE GAME", "LOAD GAME", "CONTROLS", "QUIT TO DESKTOP"};
    return items;
}

static std::string money(int m) {
    std::string s = std::to_string(std::abs(m));
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, ",");
    return (m < 0 ? "-$" : "$") + s;
}

bool Hud::project(const HudContext& ctx, const Vec3& p, float& sx, float& sy) const {
    Vec4 c = ctx.viewProj * Vec4(p, 1.f);
    if (c.w <= 0.1f) return false;
    float nx = c.x / c.w, ny = c.y / c.w;
    if (nx < -1.2f || nx > 1.2f || ny < -1.2f || ny > 1.2f) return false;
    sx = (nx * 0.5f + 0.5f) * ctx.width;
    sy = (1.f - (ny * 0.5f + 0.5f)) * ctx.height;
    return true;
}

static Vec4 mapColor(const World& w, float x, float z) {
    if (w.city.onBridge(x, z) || w.city.onRoad(x, z)) return Vec4(0.78f, 0.8f, 0.84f, 1);
    if (w.city.isWater(x, z)) return Vec4(0.10f, 0.32f, 0.48f, 1);
    switch (w.city.districtAt(x, z)) {
        case District::Beach: return Vec4(0.85f, 0.78f, 0.55f, 1);
        case District::Downtown: return Vec4(0.30f, 0.32f, 0.38f, 1);
        case District::OceanStrip: return Vec4(0.45f, 0.30f, 0.42f, 1);
        case District::Port: case District::Industrial: return Vec4(0.35f, 0.33f, 0.30f, 1);
        case District::Airport: return Vec4(0.32f, 0.42f, 0.28f, 1);
        case District::Swamp: return Vec4(0.22f, 0.30f, 0.18f, 1);
        case District::Forest: return Vec4(0.16f, 0.27f, 0.14f, 1);
        default: return Vec4(0.26f, 0.38f, 0.24f, 1);
    }
}

void Hud::drawMinimap(World& w, UI2D& ui, float x, float y, float size, float s) {
    Vec3 pp = w.playerPos();
    float heading = w.player.vehicle >= 0 ? w.vehicles[w.player.vehicle].yaw : w.player.camYaw;
    Vehicle* pv = w.playerVehicle();
    float radius = 150.f + (pv ? clampf(pv->speed() * 3.f, 0.f, 150.f) : 0.f);
    ui.rect(x - 3 * s, y - 3 * s, size + 6 * s, size + 6 * s, Vec4(0, 0, 0, 0.55f));
    const int N = 56;
    float cell = size / N;
    float ch = std::cos(heading), sh = std::sin(heading);
    // Screen up = heading direction. Local (lx, ly) in [-1,1] -> world.
    auto toWorld = [&](float lx, float ly) {
        float wx = -lx * radius, wz = -ly * radius;  // ly=-1 is top (forward)
        float rx = wx * ch + wz * sh, rz = -wx * sh + wz * ch;
        return Vec3(pp.x + rx, 0, pp.z + rz);
    };
    auto toScreen = [&](const Vec3& p, float& sx, float& sy) {
        float dx = p.x - pp.x, dz = p.z - pp.z;
        float lx = dx * ch - dz * sh, lz = dx * sh + dz * ch;  // inverse rotation
        float nx = -lx / radius, ny = -lz / radius;
        bool inside = std::fabs(nx) <= 1 && std::fabs(ny) <= 1;
        nx = clampf(nx, -1.f, 1.f); ny = clampf(ny, -1.f, 1.f);
        sx = x + (nx * 0.5f + 0.5f) * size; sy = y + (ny * 0.5f + 0.5f) * size;
        return inside;
    };
    for (int j = 0; j < N; j++)
        for (int i = 0; i < N; i++) {
            Vec3 wp = toWorld((i + 0.5f) / N * 2.f - 1.f, (j + 0.5f) / N * 2.f - 1.f);
            Vec4 c = mapColor(w, wp.x, wp.z);
            ui.rect(x + i * cell, y + j * cell, cell + 0.5f, cell + 0.5f, Vec4(c.x * 0.8f, c.y * 0.8f, c.z * 0.85f, 0.92f));
        }
    // Search area
    if (w.wanted.stars > 0 && !w.wanted.seenNow) {
        float sx, sy;
        toScreen(w.wanted.lastKnown, sx, sy);
        float r = w.wanted.searchRadius / radius * size * 0.5f;
        bool blink = std::fmod(w.time, 0.8f) < 0.4f;
        ui.ring(sx, sy, std::min(r, size), 2 * s, blink ? Vec4(1, 0.2f, 0.2f, 0.8f) : Vec4(0.3f, 0.4f, 1, 0.8f), 28);
    }
    // POIs
    for (const POI& p : w.city.pois) {
        float sx, sy;
        if (!toScreen(p.pos, sx, sy)) continue;
        ui.rect(sx - 4 * s, sy - 5 * s, 8 * s, 10 * s, Vec4(0.05f, 0.05f, 0.1f, 0.85f));
        ui.text(sx - 2.5f * s, sy - 3.5f * s, poiLabel(p.type), s, kWhite, 0, false);
    }
    // Missions
    for (int i = 0; i < (int)w.missions.defs.size(); i++) {
        if (w.missions.active >= 0 || !w.missions.available(i, w)) continue;
        float sx, sy;
        toScreen(w.missions.defs[i].start, sx, sy);
        ui.disc(sx, sy, 5 * s, kGold, 10);
        ui.text(sx - 2.5f * s, sy - 3.5f * s, w.missions.defs[i].giver.substr(0, 1), s, Vec4(0, 0, 0, 1), 0, false);
    }
    Vec3 tgt; float tr;
    if (w.missions.hasTarget(tgt, tr)) {
        float sx, sy;
        bool in = toScreen(tgt, sx, sy);
        ui.disc(sx, sy, (in ? 6 : 4) * s, Vec4(1, 0.85f, 0.1f, 1), 12);
    }
    // Police and other blips
    bool phase = std::fmod(w.time * 3.f, 1.f) < 0.5f;
    for (const Vehicle& v : w.vehicles) {
        if (!v.active || v.driver != Driver::Police || v.destroyed) continue;
        float sx, sy;
        if (!toScreen(v.pos, sx, sy)) continue;
        ui.rect(sx - 3 * s, sy - 3 * s, 6 * s, 6 * s, phase ? Vec4(1, 0.15f, 0.15f, 1) : Vec4(0.2f, 0.4f, 1, 1));
    }
    if (w.missions.missionVehicle >= 0 && w.player.vehicle != w.missions.missionVehicle) {
        float sx, sy;
        toScreen(w.vehicles[w.missions.missionVehicle].pos, sx, sy);
        ui.rect(sx - 4 * s, sy - 4 * s, 8 * s, 8 * s, kCyan);
    }
    // Player arrow (always pointing up since the map rotates).
    float cx = x + size * 0.5f, cy = y + size * 0.5f;
    ui.tri(cx, cy - 8 * s, cx - 5 * s, cy + 6 * s, cx + 5 * s, cy + 6 * s, kWhite);
    // North indicator
    float nsx, nsy;
    toScreen(pp + Vec3(0, 0, -radius * 3.f), nsx, nsy);
    ui.text(nsx - 2.5f * s, nsy - 3.5f * s, "N", s, kWhite);
    ui.frame(x - 3 * s, y - 3 * s, size + 6 * s, size + 6 * s, 2 * s, Vec4(1, 1, 1, 0.35f));
}

void Hud::drawBigMap(World& w, UI2D& ui, const HudContext& ctx) {
    const int R = 140;
    if (mapRes_ != R) {
        mapCache_.resize(R * R);
        for (int j = 0; j < R; j++)
            for (int i = 0; i < R; i++) mapCache_[j * R + i] = mapColor(w, (i + 0.5f) / R * City::WORLD, (j + 0.5f) / R * City::WORLD);
        mapRes_ = R;
    }
    float size = std::min(ctx.width, ctx.height) * 0.86f;
    float x = (ctx.width - size) * 0.5f, y = (ctx.height - size) * 0.5f;
    ui.rect(0, 0, (float)ctx.width, (float)ctx.height, Vec4(0, 0, 0, 0.7f));
    float c = size / R;
    for (int j = 0; j < R; j++)
        for (int i = 0; i < R; i++) ui.rect(x + i * c, y + j * c, c + 0.5f, c + 0.5f, mapCache_[j * R + i]);
    auto toS = [&](const Vec3& p, float& sx, float& sy) { sx = x + p.x / City::WORLD * size; sy = y + p.z / City::WORLD * size; };
    float s = std::max(1.f, std::floor(ctx.height / 360.f));
    // District labels
    for (int d = 1; d < (int)District::Count; d++) {
        float sx = 0, sy = 0; int n = 0;
        for (int cz = 0; cz < City::G; cz++)
            for (int cx = 0; cx < City::G; cx++)
                if ((int)w.city.district(cx, cz) == d) { sx += (cx + 0.5f) * City::CELL; sy += (cz + 0.5f) * City::CELL; n++; }
        if (!n) continue;
        float px, py;
        toS(Vec3(sx / n, 0, sy / n), px, py);
        ui.text(px, py, districtName((District)d), s, Vec4(1, 1, 1, 0.75f), 1);
    }
    for (const POI& p : w.city.pois) {
        float sx, sy; toS(p.pos, sx, sy);
        ui.rect(sx - 4 * s, sy - 5 * s, 8 * s, 10 * s, Vec4(0.05f, 0.05f, 0.1f, 0.9f));
        ui.text(sx - 2.5f * s, sy - 3.5f * s, poiLabel(p.type), s, kWhite, 0, false);
    }
    for (int i = 0; i < (int)w.missions.defs.size(); i++) {
        if (!w.missions.available(i, w)) continue;
        float sx, sy; toS(w.missions.defs[i].start, sx, sy);
        ui.disc(sx, sy, 5 * s, kGold, 10);
    }
    Vec3 tgt; float tr;
    if (w.missions.hasTarget(tgt, tr)) { float sx, sy; toS(tgt, sx, sy); ui.disc(sx, sy, 6 * s, Vec4(1, 0.85f, 0.1f, 1), 12); }
    float px, py; toS(w.playerPos(), px, py);
    float hd = w.player.vehicle >= 0 ? w.vehicles[w.player.vehicle].yaw : w.player.camYaw;
    Vec3 f = forwardFromYaw(hd);
    ui.disc(px, py, 6 * s, Vec4(0, 0, 0, 0.8f), 12);
    ui.line(px, py, px + f.x * 14 * s, py + f.z * 14 * s, 3 * s, kWhite);
    ui.disc(px, py, 4 * s, kWhite, 12);
    ui.text(ctx.width * 0.5f, y - 12 * s, "STATE OF CORALINA - SOLMAR BAY", 2 * s, kWhite, 1);
    ui.text(ctx.width * 0.5f, y + size + 4 * s, "H MOTEL  P PENTHOUSE  C CLOTHES  F/M FOOD  G GARAGE  A AMMO  + HOSPITAL  * POLICE  $ GAS  B MARINA  ^ HELIPAD  N CLUB", s, Vec4(1, 1, 1, 0.8f), 1);
}

void Hud::drawWorldText(World& w, UI2D& ui, const HudContext& ctx, float s) {
    Vec3 cam = w.camPos;
    for (const Ped& p : w.peds) {
        if (!p.active || p.line < 0 || p.state == PedState::Dead) continue;
        if (length(p.pos - cam) > 22.f) continue;
        float sx, sy;
        if (!project(ctx, p.pos + Vec3(0, 2.2f, 0), sx, sy)) continue;
        std::string line = p.line >= 1000 ? pedShout(p.line - 1000) : pedChatLine(p.line);
        float tw = UI2D::textWidth(line, s);
        ui.rect(sx - tw * 0.5f - 3 * s, sy - 2 * s, tw + 6 * s, 11 * s, Vec4(0, 0, 0, 0.45f));
        ui.text(sx, sy, line, s, p.line >= 1000 ? Vec4(1, 0.6f, 0.5f, 1) : kWhite, 1, false);
    }
    // Floating labels over interactive markers.
    for (const POI& poi : w.city.pois) {
        if (distXZ(poi.pos, cam) > 40.f) continue;
        float sx, sy;
        if (project(ctx, poi.pos + Vec3(0, 3.2f, 0), sx, sy)) ui.text(sx, sy, poi.name, s, Vec4(1, 1, 1, 0.9f), 1);
    }
}

// Swap keyboard prompts for controller buttons when a gamepad is in use.
static std::string prompt(const std::string& s, bool pad) {
    if (!pad) return s;
    std::string r = s;
    auto sub = [&](const std::string& a, const std::string& b) { size_t p; while ((p = r.find(a)) != std::string::npos) r.replace(p, a.size(), b); };
    sub("PRESS E", "PRESS [X]"); sub("(F)", "([Y])"); sub("PRESS ENTER", "PRESS [A]"); sub("F9 TO LOAD", "[Y] TO LOAD"); sub("ESC TO QUIT", "[B] TO QUIT");
    return r;
}

void Hud::drawControls(UI2D& ui, const HudContext& ctx, float s) {
    float W = (float)ctx.width, H = (float)ctx.height;
    if (ctx.showControls) {
        static const char* lines[] = {
            "CONTROLS (KEYBOARD/MOUSE  |  GAMEPAD)",
            "WASD MOVE / DRIVE           LEFT STICK, TRIGGERS",
            "MOUSE LOOK                  RIGHT STICK",
            "SHIFT SPRINT  SPACE JUMP    A",
            "F ENTER / EXIT VEHICLE      Y",
            "E INTERACT / SKIP DIALOGUE  X",
            "LMB SHOOT  RMB AIM          RT / LT",
            "SPACE HANDBRAKE  Q HORN     ",
            "HELI: SPACE UP, CTRL DOWN   ",
            "V CAMERA (1ST/3RD PERSON)   R3",
            "C CINEMATIC CAMERA          DPAD UP",
            "SPACE PARACHUTE (FREEFALL)  A",
            "R RADIO STATION             DPAD RIGHT",
            "T TAXI JOB (IN A TAXI)      DPAD LEFT",
            "MENUS: ARROWS/ENTER/ESC     STICK/DPAD, A, B",
            "M MAP   F3 STATS   F5 QUICKSAVE   F9 LOAD",
            "ESC PAUSE MENU              START",
        };
        float y = H * 0.2f;
        ui.rect(W * 0.5f - 200 * s, y - 10 * s, 400 * s, (float)(sizeof(lines) / sizeof(lines[0])) * 14 * s + 20 * s, Vec4(0, 0, 0, 0.8f));
        for (const char* l : lines) { ui.text(W * 0.5f - 190 * s, y, l, s * 1.5f, kWhite); y += 14 * s; }
    }
}

void Hud::drawMenu(UI2D& ui, const HudContext& ctx, float s, float top) {
    float W = (float)ctx.width, H = (float)ctx.height;
    ui.text(W * 0.5f, top, ctx.menuTitle, s * 5, kPink, 1);
    for (int i = 0; i < (int)ctx.items.size(); i++) {
        bool sel = i == ctx.menuIndex;
        float y = top + 50 * s + i * 20 * s;
        if (sel) ui.rect(W * 0.5f - 150 * s, y - 4 * s, 300 * s, 18 * s, Vec4(1, 0.4f, 0.75f, 0.25f));
        const auto& it = ctx.items[i];
        Vec4 c = sel ? kWhite : Vec4(1, 1, 1, 0.6f);
        if (it.second.empty()) ui.text(W * 0.5f, y, it.first, s * 2, c, 1);
        else {
            ui.text(W * 0.5f - 140 * s, y, it.first, s * 1.8f, c, 0);
            ui.text(W * 0.5f + 140 * s, y, sel ? "< " + it.second + " >" : it.second, s * 1.8f, sel ? kCyan : c, 2);
        }
    }
    if (!ctx.saveStatus.empty()) ui.text(W * 0.5f, top + 60 * s + ctx.items.size() * 20 * s, ctx.saveStatus, s * 1.5f, kCyan, 1);
    (void)H;
}

void Hud::draw(World& w, UI2D& ui, const HudContext& ctx) {
    float s = std::max(1.f, std::floor(ctx.height / 300.f));  // pixel scale for text
    float W = (float)ctx.width, H = (float)ctx.height;

    if (ctx.screen == Screen::Title || ctx.screen == Screen::Credits || (ctx.screen == Screen::Settings && ctx.items.size() > 0 && false)) {
        ui.rect(0, 0, W, H, Vec4(0.02f, 0.0f, 0.05f, 0.45f));
        ui.rect(0, 0, W * 0.42f, H, Vec4(0.02f, 0.0f, 0.06f, 0.55f));
        float t = ctx.titleTime;
        float big = s * 3.f;
        ui.text(40 * s, H * 0.14f, "NEXT GEN", big + s, Vec4(1.f, 0.45f + 0.1f * std::sin(t * 2.f), 0.8f, 1), 0);
        ui.text(40 * s, H * 0.14f + 30 * s, "OPEN WORLD", big + s, Vec4(1.f, 0.45f + 0.1f * std::sin(t * 2.f + 1.f), 0.8f, 1), 0);
        ui.text(40 * s, H * 0.14f + 62 * s, "SOLMAR BAY", big - s, kCyan, 0);
        if (ctx.screen == Screen::Title) {
            for (int i = 0; i < (int)ctx.items.size(); i++) {
                bool sel = i == ctx.menuIndex;
                float y = H * 0.45f + i * 24 * s;
                if (sel) ui.rect(32 * s, y - 5 * s, W * 0.3f, 22 * s, Vec4(1, 0.35f, 0.7f, 0.35f));
                ui.text(42 * s, y, ctx.items[i].first, s * 2.2f, sel ? kWhite : Vec4(1, 1, 1, 0.65f), 0);
            }
            ui.text(40 * s, H - 30 * s, prompt("ARROWS / ENTER", ctx.gamepad) + (ctx.gamepad ? "   STICK / [A]" : ""), s * 1.3f, Vec4(1, 1, 1, 0.5f), 0);
        } else {
            static const char* credits[] = {
                "A GAME BY THE NEXT GEN OPEN WORLD PROJECT", "", "ENGINE: TIDEWATER (CUSTOM C++17)",
                "RENDERING: OPENGL 3.3 HDR / OPENGL 1.1 LEGACY", "PLATFORM LAYER: SDL2 (ZLIB LICENSE)",
                "IMAGE DECODING: STB_IMAGE BY SEAN BARRETT (PUBLIC DOMAIN)", "",
                "PHOTO-SCANNED TEXTURES AND 3D MODELS:", "POLY HAVEN - POLYHAVEN.COM (CC0)", "",
                "MUSIC AND SOUND: SYNTHESIZED IN-ENGINE", "CITY, CHARACTERS AND STORY: ORIGINAL", "",
                "NOT AFFILIATED WITH ROCKSTAR GAMES OR TAKE-TWO", "", "THANK YOU FOR PLAYING!"};
            float y = H * 0.42f;
            for (const char* l : credits) { ui.text(40 * s, y, l, s * 1.4f, Vec4(1, 1, 1, 0.85f), 0); y += 12 * s; }
            ui.text(40 * s, H - 30 * s, prompt("ESC BACK", ctx.gamepad), s * 1.3f, Vec4(1, 1, 1, 0.5f), 0);
        }
        ui.text(W - 16 * s, H - 16 * s, "V0.7.1  ORIGINAL GAME - CUSTOM TIDEWATER ENGINE", s, Vec4(1, 1, 1, 0.45f), 2);
        drawControls(ui, ctx, s);
        return;
    }
    if (ctx.screen == Screen::Intro) {
        float bar = H * 0.12f;
        ui.rect(0, 0, W, bar, Vec4(0, 0, 0, 1)); ui.rect(0, H - bar, W, bar, Vec4(0, 0, 0, 1));
        struct Cap { float t0, t1; const char* text; float scale; };
        static const Cap caps[] = {{0.5f, 4.f, "CORALINA, USA", 2.5f}, {3.5f, 7.5f, "SOLMAR BAY", 5.f},
                                   {7.5f, 11.f, "FIVE YEARS AFTER CAL REYES LEFT TOWN...", 2.f}, {10.5f, 14.f, "...HE'S BACK.", 3.f}};
        for (const Cap& c : caps) {
            float t = ctx.introTime;
            if (t < c.t0 || t > c.t1) continue;
            float a = std::min(clampf((t - c.t0) * 2.f, 0, 1), clampf((c.t1 - t) * 2.f, 0, 1));
            ui.text(W * 0.5f, H * 0.46f, c.text, s * c.scale, Vec4(1, 1, 1, a), 1);
        }
        ui.text(W - 12 * s, H - bar * 0.5f - 3 * s, prompt("PRESS ENTER TO SKIP", ctx.gamepad), s, Vec4(1, 1, 1, 0.4f), 2);
        return;
    }
    if (w.cinematic && ctx.screen == Screen::Playing) {  // letterboxed film mode: no HUD clutter
        float bar = H * 0.11f;
        ui.rect(0, 0, W, bar, Vec4(0, 0, 0, 1)); ui.rect(0, H - bar, W, bar, Vec4(0, 0, 0, 1));
        if (w.subtitleTimer > 0 && !w.subtitle.empty()) ui.text(W * 0.5f, H - bar + 10 * s, w.subtitle, s * 2, kWhite, 1);
        if (w.bigTextTimer > 0) ui.text(W * 0.5f, H * 0.4f, w.bigText, s * 5, Vec4(w.bigTextColor.x, w.bigTextColor.y, w.bigTextColor.z, clampf(w.bigTextTimer, 0, 1)), 1);
        ui.text(W - 12 * s, H - bar * 0.5f - 3 * s, prompt("C: EXIT CINEMATIC", ctx.gamepad), s, Vec4(1, 1, 1, 0.4f), 2);
        return;
    }
    if (ctx.screen != Screen::Map) drawWorldText(w, ui, ctx, s);

    // ---- Minimap & bars ----
    // Touch layout keeps the bottom corners free for the thumbs: minimap goes top-left.
    bool tUI = ctx.touch && ctx.touch->enabled;
    float ty = tUI ? 34 * s : 0.f;
    float mm = std::floor(H * (tUI ? 0.22f : 0.27f));
    float mx = 16 * s, my = tUI ? 16 * s : H - mm - 30 * s;
    drawMinimap(w, ui, mx, my, mm, s);
    float barW = mm;
    float by = my + mm + 6 * s;
    ui.rect(mx, by, barW, 5 * s, Vec4(0, 0, 0, 0.6f));
    ui.rect(mx, by, barW * clampf(w.player.health / 100.f, 0, 1) * 0.66f, 5 * s, Vec4(0.35f, 0.85f, 0.4f, 0.95f));
    ui.rect(mx + barW * 0.67f, by, barW * 0.33f * clampf(w.player.armor / 100.f, 0, 1), 5 * s, Vec4(0.35f, 0.6f, 1.f, 0.95f));
    ui.rect(mx, by + 7 * s, barW * w.player.stamina, 2 * s, Vec4(1, 0.85f, 0.3f, 0.8f));

    // ---- Top right: clock, weather, money, wanted stars ----
    char buf[128];
    int hh = (int)w.env.hours, mi = (int)((w.env.hours - hh) * 60.f);
    std::snprintf(buf, sizeof(buf), "%02d:%02d  %s", hh, mi, weatherName(w.env.weather));
    ui.text(W - 16 * s, 12 * s + ty, buf, s * 2, kWhite, 2);
    ui.text(W - 16 * s, 30 * s + ty, money(w.player.money), s * 3, kGreen, 2);
    {
        bool blink = w.wanted.stars > 0 && !w.wanted.seenNow && std::fmod(w.time, 0.7f) < 0.35f;
        for (int i = 0; i < 5; i++) {
            bool on = i < w.wanted.stars;
            Vec4 c = on ? (blink ? Vec4(0.5f, 0.5f, 0.6f, 1) : kGold) : Vec4(1, 1, 1, 0.18f);
            if (on && w.wanted.flash > 0 && std::fmod(w.time, 0.2f) < 0.1f) c = kWhite;
            ui.text(W - 16 * s - (4 - i) * 20 * s, 56 * s + ty, "@", s * 3, c, 2);
        }
    }
    ui.text(W - 16 * s, 82 * s + ty, w.player.ammo > 0 ? ("PISTOL  " + std::to_string(w.player.ammo)) : "UNARMED", s * 1.5f, Vec4(1, 1, 1, 0.85f), 2);

    // ---- Vehicle info ----
    if (Vehicle* v = w.playerVehicle()) {
        float kmh = v->speed() * 3.6f;
        float vx = tUI ? W * 0.5f : W - 16 * s;
        int al = tUI ? 1 : 2;
        std::snprintf(buf, sizeof(buf), "%d", (int)kmh);
        ui.text(vx, H - 42 * s, buf, s * 4, kWhite, al);
        ui.text(vx, H - 14 * s, "KM/H", s * 1.5f, Vec4(1, 1, 1, 0.7f), al);
        ui.text(vx, H - 56 * s, v->spec().name, s * 1.5f, kCyan, al);
        float hp = clampf(v->health / 1000.f, 0, 1);
        float hx = tUI ? W * 0.5f - 40 * s : W - 16 * s - 80 * s;
        ui.rect(hx, H - 64 * s, 80 * s, 3 * s, Vec4(0, 0, 0, 0.6f));
        ui.rect(hx, H - 64 * s, 80 * s * hp, 3 * s, hp > 0.4f ? Vec4(0.9f, 0.9f, 0.9f, 0.9f) : kRed);
        if (v->spec().kind == VehicleKind::Heli) {
            std::snprintf(buf, sizeof(buf), "ALT %dM", (int)(v->pos.y));
            ui.text(vx, H - 78 * s, buf, s * 1.5f, kWhite, al);
        }
    }
    if (w.player.radioToastTimer > 0 && w.player.vehicle >= 0) {
        float a = clampf(w.player.radioToastTimer, 0, 1);
        ui.text(W * 0.5f, 14 * s, Audio::stationName(w.radioStation), s * 2, Vec4(1.f, 0.5f, 0.85f, a), 1);
    }
    if (w.districtToast > 0) {
        float a = clampf(w.districtToast, 0, 1);
        ui.text(tUI ? W * 0.5f : W - 16 * s, H - (w.player.vehicle >= 0 ? 96 : (tUI ? 70 : 30)) * s, districtName(w.lastDistrict), s * 2, Vec4(1, 1, 1, a), tUI ? 1 : 2);
    }

    // ---- Mission objective & timer ----
    if (!w.missions.objectiveText.empty()) {
        ui.text(W * 0.5f, 34 * s, w.missions.objectiveText, s * 2, kGold, 1);
    }
    if (w.missions.active >= 0) {
        const Objective& o = w.missions.defs[w.missions.active].objs[std::min(w.missions.step, (int)w.missions.defs[w.missions.active].objs.size() - 1)];
        if (o.timeLimit > 0) {
            int t = (int)std::ceil(w.missions.timer);
            std::snprintf(buf, sizeof(buf), "TIME %d:%02d", t / 60, t % 60);
            ui.text(W * 0.5f, 52 * s, buf, s * 2, t < 15 ? kRed : kWhite, 1);
        }
    }
    if (w.missions.taxiActive) {
        std::snprintf(buf, sizeof(buf), "TAXI: %s   FARES %d", w.missions.taxiStage == 0 ? "PICK UP THE FARE" : "DRIVE TO THE DESTINATION", w.missions.taxiFares);
        ui.text(W * 0.5f, 34 * s, buf, s * 2, Vec4(1, 0.9f, 0.3f, 1), 1);
    }

    // ---- Help / notifications ----
    if (w.helpTimer > 0 && !w.helpText.empty()) {
        std::string ht = prompt(w.helpText, ctx.gamepad);
        float tw = UI2D::textWidth(ht, s * 1.5f);
        float hy = tUI ? my + mm + 22 * s : 12 * s;
        ui.rect(14 * s, hy, tw + 12 * s, 16 * s, kPanel);
        ui.text(20 * s, hy + 4 * s, ht, s * 1.5f, kWhite);
    }
    float ny = tUI ? my + mm + 42 * s : 36 * s;
    for (const Notification& n : w.notes) {
        float a = clampf(n.timer, 0, 1);
        float tw = UI2D::textWidth(n.text, s * 1.5f);
        ui.rect(14 * s, ny, tw + 12 * s, 15 * s, Vec4(0.02f, 0.03f, 0.06f, 0.55f * a));
        ui.text(20 * s, ny + 4 * s, n.text, s * 1.5f, Vec4(1, 1, 1, a));
        ny += 18 * s;
    }
    if (w.subtitleTimer > 0 && !w.subtitle.empty()) {
        float tw = UI2D::textWidth(w.subtitle, s * 2);
        ui.rect(W * 0.5f - tw * 0.5f - 8 * s, H - 70 * s, tw + 16 * s, 20 * s, Vec4(0, 0, 0, 0.55f));
        ui.text(W * 0.5f, H - 64 * s, w.subtitle, s * 2, kWhite, 1);
    }
    if (w.player.bustProgress > 0.05f) {
        ui.rect(W * 0.5f - 60 * s, H * 0.62f, 120 * s, 6 * s, Vec4(0, 0, 0, 0.6f));
        ui.rect(W * 0.5f - 60 * s, H * 0.62f, 120 * s * clampf(w.player.bustProgress / 2.f, 0, 1), 6 * s, Vec4(0.3f, 0.5f, 1, 0.9f));
        ui.text(W * 0.5f, H * 0.62f - 12 * s, "BEING ARRESTED - RUN!", s * 1.5f, kWhite, 1);
    }

    // Mission results card.
    {
        const auto& r = w.missions.result;
        if (r.timer > 0 && ctx.screen == Screen::Playing) {
            float a = clampf(r.timer, 0, 1);
            float pw = 210 * s, ph = 120 * s, px = W * 0.5f - pw * 0.5f, py = H * 0.5f - 10 * s;
            ui.rect(px, py, pw, ph, Vec4(0.03f, 0.01f, 0.08f, 0.85f * a));
            ui.rect(px, py, pw, 3 * s, Vec4(1, 0.4f, 0.75f, a));
            ui.text(W * 0.5f, py + 8 * s, r.title, s * 2, Vec4(1, 1, 1, a), 1);
            static const char* medals[4] = {"", "BRONZE", "SILVER", "GOLD"};
            Vec4 mc = r.medal == 3 ? Vec4(1, 0.82f, 0.2f, a) : r.medal == 2 ? Vec4(0.8f, 0.85f, 0.9f, a) : Vec4(0.85f, 0.5f, 0.25f, a);
            int t = (int)r.time;
            std::snprintf(buf, sizeof(buf), "TIME %d:%02d", t / 60, t % 60); ui.text(px + 12 * s, py + 30 * s, buf, s * 1.5f, Vec4(1, 1, 1, a));
            std::snprintf(buf, sizeof(buf), "DAMAGE TAKEN %d", (int)r.damage); ui.text(px + 12 * s, py + 44 * s, buf, s * 1.5f, Vec4(1, 1, 1, a));
            std::snprintf(buf, sizeof(buf), "MAX HEAT %d STARS", r.maxStars); ui.text(px + 12 * s, py + 58 * s, buf, s * 1.5f, Vec4(1, 1, 1, a));
            ui.text(px + 12 * s, py + 72 * s, "REWARD " + money(r.reward), s * 1.5f, Vec4(0.45f, 0.95f, 0.5f, a));
            ui.text(W * 0.5f, py + 92 * s, std::string("RATING: ") + medals[std::max(1, std::min(3, r.medal))], s * 2.2f, mc, 1);
        }
    }
    // Social feed (top right, under the weapon line).
    {
        float fy = tUI ? 34 * s : 100 * s;  // touch: top centre, clear of the right-hand buttons
        for (const FeedPost& fpst : w.feed) {
            float a = clampf(fpst.timer, 0, 1);
            float tw = std::max(UI2D::textWidth(fpst.text, s * 1.2f), UI2D::textWidth(fpst.handle, s * 1.2f));
            float x = tUI ? W * 0.5f - (tw + 10 * s) * 0.5f : W - 16 * s - tw - 10 * s;
            ui.rect(x, fy, tw + 10 * s, 24 * s, Vec4(0.06f, 0.02f, 0.12f, 0.6f * a));
            ui.rect(x, fy, 2 * s, 24 * s, Vec4(1, 0.35f, 0.7f, a));
            ui.text(x + 6 * s, fy + 3 * s, fpst.handle.size() && fpst.handle[0] == '@' ? fpst.handle.substr(1) : fpst.handle, s * 1.2f, Vec4(1, 0.45f, 0.8f, a));
            ui.text(x + 6 * s, fy + 13 * s, fpst.text, s * 1.2f, Vec4(1, 1, 1, a));
            fy += 28 * s;
        }
    }
    if (w.player.robProgress > 0.05f) {
        ui.rect(W * 0.5f - 60 * s, H * 0.58f, 120 * s, 6 * s, Vec4(0, 0, 0, 0.6f));
        ui.rect(W * 0.5f - 60 * s, H * 0.58f, 120 * s * clampf(w.player.robProgress / 4.f, 0, 1), 6 * s, Vec4(0.4f, 1.f, 0.5f, 0.95f));
    }
    if (w.player.vehicle < 0 && (w.player.freefall || w.player.parachute)) {
        float alt = w.player.pos.y - w.city.groundHeight(w.player.pos.x, w.player.pos.z);
        std::snprintf(buf, sizeof(buf), "ALT %dM", (int)alt);
        ui.text(W * 0.5f, H * 0.2f, buf, s * 3, kWhite, 1);
        if (w.player.freefall) ui.text(W * 0.5f, H * 0.2f + 26 * s, ctx.gamepad ? "PRESS [A] TO OPEN PARACHUTE" : "PRESS SPACE TO OPEN PARACHUTE", s * 2, alt < 60.f && std::fmod(w.time, 0.4f) < 0.2f ? kRed : kGold, 1);
    }

    if (ctx.touch && ctx.screen == Screen::Playing) ctx.touch->draw(ui, W, H, s);

    // Crosshair on foot.
    if (w.player.vehicle < 0 && w.player.life == LifeState::Alive && ctx.screen == Screen::Playing) {
        float cx = W * 0.5f, cy = H * 0.5f;
        Vec4 c = w.player.aiming ? Vec4(1, 1, 1, 0.9f) : Vec4(1, 1, 1, 0.35f);
        ui.rect(cx - 1 * s, cy - 6 * s, 2 * s, 4 * s, c); ui.rect(cx - 1 * s, cy + 2 * s, 2 * s, 4 * s, c);
        ui.rect(cx - 6 * s, cy - 1 * s, 4 * s, 2 * s, c); ui.rect(cx + 2 * s, cy - 1 * s, 4 * s, 2 * s, c);
    }

    // Big center text.
    if (w.bigTextTimer > 0 && !w.bigText.empty()) {
        float a = clampf(w.bigTextTimer, 0, 1);
        ui.text(W * 0.5f, H * 0.38f, w.bigText, s * 5, Vec4(w.bigTextColor.x, w.bigTextColor.y, w.bigTextColor.z, a), 1);
    }
    if (w.player.life != LifeState::Alive) {
        ui.rect(0, 0, W, H, Vec4(0.2f, 0.0f, 0.0f, clampf(w.player.lifeTimer * 0.3f, 0, 0.45f)));
        ui.text(W * 0.5f, H * 0.45f, w.player.life == LifeState::Dead ? "DOWN AND OUT" : "ARRESTED", s * 6, w.player.life == LifeState::Dead ? kRed : Vec4(0.5f, 0.7f, 1, 1), 1);
    }

    if (ctx.screen == Screen::Map) drawBigMap(w, ui, ctx);

    if (ctx.showStats) {
        std::snprintf(buf, sizeof(buf), "%.0f FPS  %.1f MS  DRAWS %d  INST %d  CHUNKS %d  SCALE %.2f", ctx.fps, ctx.frameMs, ctx.stats.drawCalls,
                      ctx.stats.instances, ctx.stats.chunksDrawn, ctx.renderScale);
        ui.text(W * 0.5f, H - 12 * s, buf, s, kGreen, 1);
        std::snprintf(buf, sizeof(buf), "%s | PROFILE %s | VEH %d PEDS %d | POS %.0f %.0f", ctx.rendererName, profileName(w.settings.profile),
                      (int)std::count_if(w.vehicles.begin(), w.vehicles.end(), [](const Vehicle& v) { return v.active; }),
                      (int)std::count_if(w.peds.begin(), w.peds.end(), [](const Ped& p) { return p.active; }), w.playerPos().x, w.playerPos().z);
        ui.text(W * 0.5f, H - 22 * s, buf, s, kGreen, 1);
    }

    if (ctx.screen == Screen::Paused || ctx.screen == Screen::Settings) {
        ui.rect(0, 0, W, H, Vec4(0.02f, 0.0f, 0.06f, 0.65f));
        drawMenu(ui, ctx, s, H * 0.18f);
        if (ctx.screen == Screen::Paused) {
            int total = 0;
            for (const MissionDef& d : w.missions.defs) total += !d.repeatable;
            std::snprintf(buf, sizeof(buf), "STORY %d/%d   MONEY %s   DAY %d", w.missions.storyCompleted(), total, money(w.player.money).c_str(), w.env.day);
            ui.text(W * 0.5f, H - 30 * s, buf, s * 1.5f, Vec4(1, 1, 1, 0.7f), 1);
        } else {
            ui.text(W * 0.5f, H - 30 * s, prompt("LEFT / RIGHT TO CHANGE    ESC BACK", ctx.gamepad), s * 1.5f, Vec4(1, 1, 1, 0.6f), 1);
        }
    }
    drawControls(ui, ctx, s);
}

}  // namespace tw
