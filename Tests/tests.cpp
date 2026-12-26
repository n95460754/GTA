// Unit tests (no framework dependency). Run: ./ngow_tests   (exit code 0 = all passed)
#include "Game/World.h"
#include "Game/SaveGame.h"
#include "Game/Game.h"
#include "AI/AI.h"
#include "Audio/Audio.h"
#include "Engine/Render/Font5x7.h"
#include <cstdio>
#include <cmath>
#include <functional>
#include <vector>
#include <string>

using namespace tw;

static int gFail = 0, gPass = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (cond) gPass++;                                                                \
        else { gFail++; std::printf("  FAILED: %s  (%s:%d)\n", #cond, __FILE__, __LINE__); } \
    } while (0)

static std::vector<std::pair<std::string, std::function<void()>>>& registry() {
    static std::vector<std::pair<std::string, std::function<void()>>> r;
    return r;
}
struct Reg { Reg(const char* n, std::function<void()> f) { registry().push_back({n, f}); } };
#define TEST(name) static void name(); static Reg reg_##name(#name, name); static void name()

static bool near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) < e; }

// Shared generated world (generation takes ~1 s).
static World& sharedWorld() {
    static World* w = nullptr;
    if (!w) {
        w = new World();
        w->headless = true;
        w->vehicles.reserve(192);
        w->peds.reserve(256);
        w->settings.applyProfile(QualityProfile::Medium);
        w->city.generate(1337, 1, w->col, 4);
        w->missions.build(w->city);
        w->player.pos = w->city.playerStart;
    }
    return *w;
}

TEST(math_inverse_and_lookat) {
    Mat4 p = Mat4::perspective(1.f, 1.6f, 0.1f, 500.f) * Mat4::lookAt(Vec3(3, 4, 5), Vec3(0, 0, 0), Vec3(0, 1, 0));
    Mat4 i = p * p.inverse();
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) CHECK(near(i.at(r, c), r == c ? 1.f : 0.f, 1e-3f));
    Vec4 v = Mat4::lookAt(Vec3(0, 0, 0), Vec3(0, 0, -1), Vec3(0, 1, 0)) * Vec4(0, 0, -5, 1);
    CHECK(near(v.z, -5.f));
    CHECK(near(length(forwardFromYaw(0.7f)), 1.f));
    CHECK(near(dot(forwardFromYaw(1.1f), rightFromYaw(1.1f)), 0.f));
    // right = forward x up
    Vec3 r = cross(forwardFromYaw(0.3f), Vec3(0, 1, 0));
    CHECK(near(r.x, rightFromYaw(0.3f).x) && near(r.z, rightFromYaw(0.3f).z));
}

TEST(frustum_culling) {
    Mat4 vp = Mat4::perspective(1.f, 1.f, 0.1f, 100.f) * Mat4::lookAt(Vec3(0, 0, 0), Vec3(0, 0, -1), Vec3(0, 1, 0));
    Frustum f; f.fromMatrix(vp);
    CHECK(f.aabbVisible(Vec3(-1, -1, -10), Vec3(1, 1, -8)));
    CHECK(!f.aabbVisible(Vec3(-1, -1, 8), Vec3(1, 1, 10)));
    CHECK(!f.aabbVisible(Vec3(-1, -1, -300), Vec3(1, 1, -200)));
}

TEST(collision_push_and_raycast) {
    StaticWorld s;
    s.reset(-100, -100, 100, 100, 10);
    s.add({Vec3(0, 0, 0), Vec3(10, 10, 10), COL_SOLID | COL_BLOCKS_SIGHT});
    Vec3 p(-0.2f, 0, 5);
    CHECK(s.pushCircle(p, 0.5f, 0, 2));
    CHECK(p.x <= -0.49f);
    Vec3 q(-5, 0, 5);
    CHECK(!s.pushCircle(q, 0.5f, 0, 2));
    Vec3 above(5, 0, 5);
    CHECK(!s.pushCircle(above, 0.5f, 11, 13));  // vertical separation
    RayHit h;
    CHECK(s.raycast(Vec3(-20, 5, 5), Vec3(1, 0, 0), 100, h));
    CHECK(near(h.t, 20.f, 1e-2f));
    CHECK(near(h.normal.x, -1.f));
    CHECK(!s.lineOfSight(Vec3(-5, 5, 5), Vec3(15, 5, 5)));
    CHECK(s.lineOfSight(Vec3(-5, 5, -5), Vec3(15, 5, -5)));
    CHECK(near(s.supportHeight(5, 5, 0.3f, 12.f, 0.f), 10.f));
    CHECK(near(s.supportHeight(5, 5, 0.3f, 5.f, 0.f), 0.f));
}

TEST(city_is_deterministic_and_connected) {
    World& w = sharedWorld();
    World other;
    other.city.generate(1337, 1, other.col, 2);
    CHECK(other.city.instances.size() == w.city.instances.size());
    CHECK(other.col.count() == w.col.count());
    // All districts appear.
    int seen[(int)District::Count] = {};
    for (int z = 0; z < City::G; z++) for (int x = 0; x < City::G; x++) seen[(int)w.city.district(x, z)]++;
    for (int d = 0; d < (int)District::Count; d++) CHECK(seen[d] > 0);
    // Bridge to the island exists and is drivable (not water).
    bool bridge = false;
    for (float x = 1900; x < 2400; x += 5) if (w.city.onBridge(x, City::BRIDGE_ROW * City::CELL)) { bridge = true; CHECK(!w.city.isWater(x, City::BRIDGE_ROW * City::CELL)); }
    CHECK(bridge);
    CHECK(w.city.isWater(City::WORLD + 200, 500));
    CHECK(!w.city.isWater(w.city.playerStart.x, w.city.playerStart.z));
    // Road graph: the diner node can reach the marina node.
    const POI* diner = w.city.findPOI(POIType::Diner);
    const POI* marina = w.city.findPOI(POIType::Marina);
    CHECK(diner && marina);
    int a = w.city.nearestNode(diner->pos), b = w.city.nearestNode(marina->pos);
    std::vector<int> seenN(w.city.nodes.size(), 0), stack = {a};
    seenN[a] = 1;
    while (!stack.empty()) { int n = stack.back(); stack.pop_back(); for (int nb : w.city.nodes[n].nb) if (nb >= 0 && !seenN[nb]) { seenN[nb] = 1; stack.push_back(nb); } }
    CHECK(seenN[b] == 1);
    CHECK(!w.city.signalNodes.empty());
    CHECK(w.city.penthouse.floorY > 100.f);
}

TEST(traffic_signals_never_both_green) {
    World& w = sharedWorld();
    int node = w.city.signalNodes[0];
    float t0 = w.time;
    for (int i = 0; i < 240; i++) {
        w.time = t0 + i * 0.1f;
        CHECK(!(trafficSignalGreen(w, node, true) && trafficSignalGreen(w, node, false)));
    }
    w.time = t0;
}

TEST(vehicle_physics_accelerate_brake_steer) {
    World& w = sharedWorld();
    int n = w.city.nearestNode(Vec3(1200, 0, 1200));
    int id = w.spawnVehicle(VehicleClass::Sedan, w.city.nodes[n].pos + Vec3(0, 0, 15), 0, Driver::Player);
    CHECK(id >= 0);
    Vehicle& v = w.vehicles[id];
    v.pos = w.city.nodes[n].pos + Vec3(-2.5f, 0, 15); v.yaw = 0;
    v.ctl.throttle = 1;
    for (int i = 0; i < 180; i++) stepVehiclePhysics(v, w, 1.f / 60.f);
    float sp = v.forwardSpeed();
    CHECK(sp > 10.f && sp < v.spec().maxSpeed);
    v.ctl.throttle = 0; v.ctl.steer = 1;  // steer right
    float yaw0 = v.yaw;
    Vec3 right0 = v.right();
    Vec3 p0 = v.pos;
    for (int i = 0; i < 30; i++) stepVehiclePhysics(v, w, 1.f / 60.f);
    CHECK(wrapAngle(v.yaw - yaw0) < 0);              // right turn = decreasing yaw
    CHECK(dot(v.pos - p0, right0) > 0);              // and the car moved to its right
    v.ctl.steer = 0; v.ctl.brake = 1;
    int steps = 0;
    while (v.forwardSpeed() > 0.5f && steps < 600) { stepVehiclePhysics(v, w, 1.f / 60.f); steps++; }
    CHECK(steps < 240);  // stops within 4 s
    for (int i = 0; i < 60; i++) stepVehiclePhysics(v, w, 1.f / 60.f);
    CHECK(v.forwardSpeed() < 0.f);  // holding brake at standstill reverses
    CHECK(std::isfinite(v.pos.x) && std::isfinite(v.pos.z));
    v.active = false;
}

TEST(vehicle_hits_building_takes_damage) {
    World& w = sharedWorld();
    // Find a solid building collider and drive into it.
    int target = -1;
    for (int i = 0; i < w.col.count(); i++) {
        const AABB& b = w.col.box(i);
        if ((b.flags & COL_BLOCKS_SIGHT) && b.mx.y > 10 && (b.mx.x - b.mn.x) > 10 && b.mn.x > 500) { target = i; break; }
    }
    CHECK(target >= 0);
    const AABB& b = w.col.box(target);
    Vec3 c((b.mn.x + b.mx.x) * 0.5f, City::ROAD_Y, b.mn.z - 12.f);
    int id = w.spawnVehicle(VehicleClass::Sedan, c, 0, Driver::Player);
    Vehicle& v = w.vehicles[id];
    v.vel = Vec3(0, 0, 20.f);
    for (int i = 0; i < 120; i++) stepVehiclePhysics(v, w, 1.f / 60.f);
    CHECK(v.pos.z < b.mn.z);  // did not tunnel through
    CHECK(v.health < 1000.f);
    v.active = false;
}

TEST(wanted_levels_and_evasion) {
    World& w = sharedWorld();
    clearWanted(w);
    CHECK(starsForHeat(0) == 0);
    CHECK(starsForHeat(1) == 1);
    CHECK(starsForHeat(3.5f) == 2);
    CHECK(starsForHeat(20) == 5);
    addHeatDirect(w, 4.f);
    CHECK(w.wanted.stars == 2);
    clearWanted(w);
    CHECK(w.wanted.stars == 0 && w.wanted.heat == 0);
}

TEST(witness_reports_crime_after_phone_call) {
    World& w = sharedWorld();
    clearWanted(w);
    for (Ped& p : w.peds) p.active = false;
    for (Vehicle& v : w.vehicles) if (v.driver == Driver::Police) v.active = false;
    Vec3 pos = w.city.playerStart;
    w.player.pos = pos;
    int id = w.spawnPed(PedType::Resident, pos + Vec3(0, 0, 6), 0);
    w.peds[id].state = PedState::Idle; w.peds[id].stateTimer = 100;
    reportCrime(w, pos, 2.f, false, "TEST");
    CHECK(w.wanted.stars == 0);           // not yet: the witness is still calling
    CHECK(w.peds[id].witnessTimer > 0);
    for (int i = 0; i < 60 * 8; i++) updatePedestrians(w, 1.f / 60.f);
    CHECK(w.wanted.stars >= 1);
    clearWanted(w);
    // A witness who is killed before calling cannot report.
    int id2 = w.spawnPed(PedType::Resident, pos + Vec3(0, 0, -5), 0);
    for (Ped& p : w.peds) if (&p != &w.peds[id2]) p.active = false;
    w.peds[id2].state = PedState::Idle; w.peds[id2].stateTimer = 100;
    reportCrime(w, pos, 2.f, false, "TEST");
    w.peds[id2].state = PedState::Dead;
    for (int i = 0; i < 60 * 8; i++) updatePedestrians(w, 1.f / 60.f);
    CHECK(w.wanted.stars == 0);
    for (Ped& p : w.peds) p.active = false;
}

TEST(environment_day_night_weather) {
    Environment e;
    e.hours = 12; CHECK(e.night() < 0.05f); CHECK(e.sunDir().y > 0.5f);
    e.hours = 0; CHECK(e.night() > 0.95f);
    e.hours = 6.5f; Vec3 s = e.sunDir(); CHECK(s.x > 0.5f);  // sunrise over the ocean (east)
    Rng r(1);
    e.hours = 23.9f; e.update(60.f, r); CHECK(e.day == 2);
    e.setWeather(Weather::Storm, true);
    CHECK(e.rain > 0.9f && e.wet > 0.9f);
    FrameParams fp; e.fillFrame(fp);
    CHECK(fp.fogDensity > 0.001f);
}

TEST(settings_profiles_scale) {
    Settings s;
    s.applyProfile(QualityProfile::Ultra); int ultraTraffic = s.maxTraffic; float ultraDraw = s.drawDistance;
    s.applyProfile(QualityProfile::Low); CHECK(s.maxTraffic < ultraTraffic && s.drawDistance < ultraDraw && !s.shadows);
    s.applyProfile(QualityProfile::Legacy); CHECK(s.legacyRenderer && s.maxLights == 0);
    CHECK(s.save("test_settings.ini"));
    Settings t; CHECK(t.load("test_settings.ini")); CHECK(t.profile == QualityProfile::Legacy);
    std::remove("test_settings.ini");
}

TEST(save_load_roundtrip) {
    World& w = sharedWorld();
    w.player.money = 12345; w.player.ammo = 77; w.player.ownsPenthouse = true;
    w.missions.completed[0] = true; w.missions.completed[1] = false;
    w.env.hours = 19.5f;
    CHECK(saveGame(w, "test_save.sav"));
    w.player.money = 0; w.player.ammo = 0; w.player.ownsPenthouse = false; w.missions.completed[0] = false; w.env.hours = 3;
    CHECK(loadGame(w, "test_save.sav"));
    CHECK(w.player.money == 12345 && w.player.ammo == 77 && w.player.ownsPenthouse);
    CHECK(w.missions.completed[0] && !w.missions.completed[1]);
    CHECK(near(w.env.hours, 19.5f, 0.01f));
    std::remove("test_save.sav");
    CHECK(!loadGame(w, "does_not_exist.sav"));
    w.missions.completed.assign(w.missions.completed.size(), false);
}

TEST(mission_chain_requirements) {
    World& w = sharedWorld();
    w.missions.completed.assign(w.missions.defs.size(), false);
    w.env.hours = 12;
    CHECK(w.missions.available(0, w));
    CHECK(!w.missions.available(1, w));
    w.missions.completed[0] = w.missions.completed[1] = w.missions.completed[2] = true;
    CHECK(!w.missions.available(3, w));  // NEON NIGHTS is night-only
    w.env.hours = 22;
    CHECK(w.missions.available(3, w));
    for (const MissionDef& m : w.missions.defs)
        for (const Objective& o : m.objs)
            if (o.type == ObjType::Checkpoints) CHECK(o.checkpoints.size() >= 2);
    w.missions.completed.assign(w.missions.defs.size(), false);
}

TEST(audio_renders_offline) {
    Audio a;  // no device: render() can still be driven directly
    std::vector<float> buf(2048 * 2);
    a.render(buf.data(), 2048);
    bool finite = true;
    for (float s : buf) if (!std::isfinite(s) || std::fabs(s) > 1.f) finite = false;
    CHECK(finite);
    CHECK(std::string(Audio::stationName(1)) == "NEON DRIFT FM");
}

TEST(font_atlas) {
    std::vector<uint8_t> px;
    buildFontAtlas(px);
    CHECK((int)px.size() == kFontAtlasW * kFontAtlasH);
    int lit = 0; for (uint8_t p : px) lit += p > 0;
    CHECK(lit > 500);
    float u0, v0, u1, v1;
    glyphUV('a', u0, v0, u1, v1);
    float U0, V0, U1, V1;
    glyphUV('A', U0, V0, U1, V1);
    CHECK(u0 == U0 && v0 == V0);
}

TEST(traffic_and_peds_populate) {
    World& w = sharedWorld();
    for (Vehicle& v : w.vehicles) v.active = false;
    for (Ped& p : w.peds) p.active = false;
    w.player.vehicle = -1;
    w.player.pos = Vec3(1450, City::LAND_Y, 1250);
    w.time = 10;
    w.env.hours = 12;
    for (int i = 0; i < 60 * 6; i++) {
        float dt = 1.f / 60.f;
        w.time += dt;
        updateTraffic(w, dt);
        for (Vehicle& v : w.vehicles) if (v.active) stepVehiclePhysics(v, w, dt);
        resolveVehicleCollisions(w);
        updatePedestrians(w, dt);
    }
    int cars = 0, peds = 0;
    for (Vehicle& v : w.vehicles) if (v.active) { cars++; CHECK(std::isfinite(v.pos.x)); }
    for (Ped& p : w.peds) peds += p.active;
    CHECK(cars >= 10);
    CHECK(peds >= 10);
    // Traffic actually moves along roads.
    float moving = 0;
    for (Vehicle& v : w.vehicles) if (v.active && v.speed() > 3.f) moving++;
    CHECK(moving >= 3);
}

TEST(controller_mapping) {
    InputState in;
    float latch = 0;
    in.padConnected = true; in.usingGamepad = true;
    in.padRT = 1.f; in.padLT = 0.f; in.padLX = -0.5f; in.padRX = 0.5f;
    Controls c = Game::mapControls(in, latch);
    CHECK(c.gamepad);
    CHECK(near(c.throttle, 1.f) && near(c.steer, -0.5f));
    CHECK(near(c.padLookX, 0.25f));            // squared response curve
    CHECK(c.fire);                              // RT fires on foot
    in.padPressed[(int)PadButton::Y] = true;
    c = Game::mapControls(in, latch);
    CHECK(c.enterExit);
    in.padPressed[(int)PadButton::Y] = false;
    in.padPressed[(int)PadButton::B] = true;
    c = Game::mapControls(in, latch);
    CHECK(c.back);
    in.padPressed[(int)PadButton::B] = false;
    // A left-stick flick steps the menu exactly once.
    in.padLY = 0.9f;
    c = Game::mapControls(in, latch); CHECK(c.menuDown);
    c = Game::mapControls(in, latch); CHECK(!c.menuDown);
    in.padLY = 0.f; c = Game::mapControls(in, latch);
    in.padLY = -0.9f; c = Game::mapControls(in, latch); CHECK(c.menuUp);
}

TEST(touch_controls_mapping) {
    TouchControls tc; tc.enabled = true;
    InputState in;
    // Finger 1: joystick, dragged right/up. Finger 2: on the GAS pedal (in a vehicle).
    in.touches[0] = TouchPoint(); in.touches[0].id = 1; in.touches[0].active = in.touches[0].began = true;
    in.touches[0].x = in.touches[0].startX = 0.2f; in.touches[0].y = in.touches[0].startY = 0.7f;
    tc.apply(in, true, true, false, 16.f / 9.f, 1280, 720);
    in.touches[0].began = false; in.touches[0].x = 0.26f; in.touches[0].y = 0.65f;
    in.touches[1] = TouchPoint(); in.touches[1].id = 2; in.touches[1].active = in.touches[1].began = true;
    in.touches[1].x = 0.91f; in.touches[1].y = 0.72f;
    tc.releaseAll(in);
    tc.apply(in, true, true, false, 16.f / 9.f, 1280, 720);
    CHECK(in.padLX > 0.5f && in.padLY < -0.2f);
    CHECK(in.padRT > 0.5f);
    float sens0 = 0; Controls c = Game::mapControls(in, sens0);
    CHECK(c.throttle > 0.5f && c.steer > 0.5f);
    // A tap on EXIT presses Y (enter/exit vehicle) exactly on the first frame.
    InputState in2;
    in2.touches[0] = TouchPoint(); in2.touches[0].id = 3; in2.touches[0].active = in2.touches[0].began = true;
    in2.touches[0].x = 0.66f; in2.touches[0].y = 0.62f;
    tc.releaseAll(in2); tc.apply(in2, true, true, false, 16.f / 9.f, 1280, 720);
    float sens1 = 0; CHECK(Game::mapControls(in2, sens1).enterExit);
}

int main() {
    for (auto& t : registry()) {
        int before = gFail;
        t.second();
        std::printf("[%s] %s\n", gFail == before ? " OK " : "FAIL", t.first.c_str());
    }
    std::printf("\n%d checks passed, %d failed\n", gPass, gFail);
    return gFail ? 1 : 0;
}
