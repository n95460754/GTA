#include "Game.h"
#include "SaveGame.h"
#include "../AI/AI.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <thread>
#include <fstream>

namespace tw {

static const float kFixedDt = 1.f / 60.f;
static bool gAutoDrive = false;

static Outfit makeOutfit(int i) {
    Outfit o;
    o.skin = Vec3(0.78f, 0.58f, 0.43f);
    o.hair = Vec3(0.08f, 0.06f, 0.05f);
    static const Vec3 shirts[8] = {{0.15f, 0.55f, 0.62f}, {0.95f, 0.95f, 0.95f}, {0.9f, 0.35f, 0.5f}, {0.12f, 0.12f, 0.14f},
                                   {0.95f, 0.75f, 0.25f}, {0.45f, 0.8f, 0.55f}, {0.55f, 0.35f, 0.85f}, {0.85f, 0.25f, 0.2f}};
    static const Vec3 pants[8] = {{0.85f, 0.8f, 0.68f}, {0.2f, 0.25f, 0.4f}, {0.95f, 0.95f, 0.92f}, {0.12f, 0.12f, 0.14f},
                                  {0.3f, 0.3f, 0.32f}, {0.85f, 0.8f, 0.68f}, {0.1f, 0.1f, 0.12f}, {0.2f, 0.22f, 0.3f}};
    o.shirt = shirts[i & 7]; o.pants = pants[i & 7];
    o.hat = i == 4 || i == 6;
    o.sunglasses = i % 2 == 0;
    o.jacket = i == 3;
    o.hatColor = Vec3(0.95f, 0.95f, 0.92f);
    return o;
}

std::string Game::savePath() const { return userPath_ + "save1.sav"; }

void Game::initWorld(uint32_t seed, int detail) {
    World& w = world;
    w.vehicles.reserve(192);
    w.peds.reserve(256);
    w.particles.reserve(1600);
    unsigned hc = std::thread::hardware_concurrency();
    w.city.generate(seed, detail, w.col, (int)std::max(1u, std::min(8u, hc ? hc : 4u)));
    w.missions.build(w.city);
    w.player.pos = w.city.playerStart;
    w.player.yaw = w.player.camYaw = w.city.playerStartYaw;
    w.player.outfit = makeOutfit(0);
    w.env.hours = 9.5f;
    w.env.setWeather(Weather::Clear, true);
    spotState_.assign(w.city.parking.size(), 0);
    w.poiCooldown.assign(w.city.pois.size(), 0.f);
    w.animals.reserve(160);
    w.pickups.reserve(64);
    w.camPos = w.player.pos + Vec3(0, 3, -5);
}

// ---------------------------------------------------------------------------------------------
Controls Game::readControls(const InputState& in) { return mapControls(in, stickLatch_); }

// Pure input mapping (unit-testable). stickLatch turns left-stick flicks into single menu steps.
Controls Game::mapControls(const InputState& in, float& stickLatch) {
    Controls c;
    c.gamepad = in.usingGamepad;
    float kx = (in.isDown(Key::D) ? 1.f : 0.f) - (in.isDown(Key::A) ? 1.f : 0.f);
    float ky = (in.isDown(Key::W) ? 1.f : 0.f) - (in.isDown(Key::S) ? 1.f : 0.f);
    c.moveX = clampf(kx + in.padLX, -1, 1);
    c.moveY = clampf(ky - in.padLY, -1, 1);
    c.lookX = in.mouseDX;
    c.lookY = in.mouseDY;
    auto curve = [](float v) { return (v < 0 ? -1.f : 1.f) * v * v; };  // fine control near centre
    c.padLookX = curve(in.padRX);
    c.padLookY = curve(in.padRY);
    c.throttle = std::max(in.isDown(Key::W) || in.isDown(Key::Up) ? 1.f : 0.f, in.padRT);
    c.brake = std::max(in.isDown(Key::S) || in.isDown(Key::Down) ? 1.f : 0.f, in.padLT);
    c.steer = clampf(kx + (in.isDown(Key::Right) ? 1.f : 0.f) - (in.isDown(Key::Left) ? 1.f : 0.f) + in.padLX, -1, 1);
    c.handbrake = in.isDown(Key::Space) || in.padDown[(int)PadButton::RB];
    c.lift = (in.isDown(Key::Space) ? 1.f : 0.f) - (in.isDown(Key::LCtrl) ? 1.f : 0.f) + (in.padDown[(int)PadButton::A] ? 1.f : 0.f) - (in.padDown[(int)PadButton::B] ? 1.f : 0.f);
    c.sprint = in.isDown(Key::LShift) || in.padDown[(int)PadButton::A];
    c.jump = in.wasPressed(Key::Space) || in.padWasPressed(PadButton::A);
    c.enterExit = in.wasPressed(Key::F) || in.padWasPressed(PadButton::Y);
    c.interact = in.wasPressed(Key::E) || in.padWasPressed(PadButton::X);
    c.fire = in.mouseLeft || in.padRT > 0.5f;
    c.firePressed = in.mouseLeftPressed || (in.padRT > 0.5f);
    c.aim = in.mouseRight || in.padLT > 0.5f;
    c.horn = in.isDown(Key::Q) || in.padDown[(int)PadButton::LStick];
    c.camToggle = in.wasPressed(Key::V) || in.padWasPressed(PadButton::RStick);
    c.radio = in.wasPressed(Key::R) || in.padWasPressed(PadButton::DRight);
    c.map = in.wasPressed(Key::M) || in.padWasPressed(PadButton::Back);
    c.pause = in.wasPressed(Key::Escape) || in.padWasPressed(PadButton::Start);
    c.taxi = in.wasPressed(Key::T);
    c.quickSave = in.wasPressed(Key::F5);
    c.quickLoad = in.wasPressed(Key::F9);
    c.stats = in.wasPressed(Key::F3);
    c.menuUp = in.wasPressed(Key::Up) || in.wasPressed(Key::W) || in.padWasPressed(PadButton::DUp);
    c.menuDown = in.wasPressed(Key::Down) || in.wasPressed(Key::S) || in.padWasPressed(PadButton::DDown);
    c.menuLeft = in.wasPressed(Key::Left) || in.wasPressed(Key::A) || in.padWasPressed(PadButton::DLeft);
    c.menuRight = in.wasPressed(Key::Right) || in.wasPressed(Key::D) || in.padWasPressed(PadButton::DRight);
    // Left stick / d-pad navigate menus (one step per flick).
    float sy = in.padLY;
    bool up = false, down = false;
    if (std::fabs(sy) > 0.6f && std::fabs(stickLatch) < 0.6f) { up = sy < 0; down = sy > 0; }
    stickLatch = sy;
    c.menuUp = c.menuUp || up;
    c.menuDown = c.menuDown || down;
    c.back = in.wasPressed(Key::Escape) || in.padWasPressed(PadButton::B);
    c.cinematic = in.wasPressed(Key::C) || in.padWasPressed(PadButton::DUp);
    if (in.padWasPressed(PadButton::DLeft)) c.taxi = true;
    c.menuSelect = in.wasPressed(Key::Enter) || in.wasPressed(Key::Space) || in.wasPressed(Key::E) || in.padWasPressed(PadButton::A);
    return c;
}

// ---------------------------------------------------------------------------------------------
void Game::updatePlayerOnFoot(float dt, const Controls& c) {
    World& w = world;
    Player& p = w.player;
    p.aiming = c.aim;
    Vec3 f = forwardFromYaw(p.camYaw), r = rightFromYaw(p.camYaw);
    Vec3 wish = f * c.moveY + r * c.moveX;
    float wl = length(wish);
    if (wl > 1.f) wish = wish / wl;
    float lvl;
    bool water = !p.inPenthouse && w.city.isWater(p.pos.x, p.pos.z, &lvl) && p.pos.y < lvl + 0.5f;
    bool wading = water && lvl > -0.1f;  // shallow marsh ponds: wade, don't swim
    if (wading) water = false;
    p.swimming = water;
    bool sprint = c.sprint && p.stamina > 0.05f && wl > 0.1f && !water;
    p.sprinting = sprint;
    float spd = water ? 2.0f : p.aiming ? 2.2f : sprint ? 7.0f : 4.2f;
    if (wading) spd *= 0.55f;
    if (sprint) p.stamina = std::max(0.f, p.stamina - dt * 0.12f);
    else p.stamina = std::min(1.f, p.stamina + dt * 0.2f);
    Vec3 desired = wish * spd;
    float accel = (p.onGround || water) ? 12.f : 2.5f;
    float k = std::min(1.f, accel * dt);
    p.vel.x += (desired.x - p.vel.x) * k;
    p.vel.z += (desired.z - p.vel.z) * k;
    if (p.aiming) p.yaw = p.camYaw;
    else if (wl > 0.1f) {
        float ty = yawFromDir(wish);
        p.yaw = p.yaw + clampf(wrapAngle(ty - p.yaw), -12.f * dt, 12.f * dt);
    }
    if (water) {
        p.pos.y = lerpf(p.pos.y, lvl - 1.25f, 1.f - std::exp(-dt * 5.f));
        p.vel.y = 0;
        p.onGround = false;
    } else {
        float hAbove = p.pos.y - (p.inPenthouse ? w.city.penthouse.floorY : w.city.groundHeight(p.pos.x, p.pos.z));
        if (!p.onGround && hAbove > 18.f && !p.parachute) p.freefall = true;
        if (p.freefall && !p.parachute && c.jump) {
            p.parachute = true; p.freefall = false;
            w.sound(SoundType::Door, p.pos, 1.f);
        }
        if (p.parachute) {
            p.vel.y = approach(p.vel.y, -4.5f, 30.f * dt);
            Vec3 f = forwardFromYaw(p.yaw);
            float sp = 6.f + 4.f * std::min(1.f, wl);
            float kk = 1.f - std::exp(-dt * 1.5f);
            p.vel.x = lerpf(p.vel.x, f.x * sp, kk);
            p.vel.z = lerpf(p.vel.z, f.z * sp, kk);
        } else {
            p.vel.y = std::max(p.vel.y - 22.f * dt, -55.f);
            if (p.freefall) {  // skydiving: steer with the stick/keys
                float kk = 1.f - std::exp(-dt * 1.2f);
                p.vel.x = lerpf(p.vel.x, wish.x * 14.f, kk);
                p.vel.z = lerpf(p.vel.z, wish.z * 14.f, kk);
            }
            if (p.onGround && c.jump) { p.vel.y = 6.f; p.onGround = false; }
        }
    }
    if (water && (p.freefall || p.parachute)) { p.freefall = p.parachute = false; w.sound(SoundType::Splash, p.pos, 1.f); }
    p.pos += p.vel * dt;
    if (!water) {
        float cityGround = p.inPenthouse ? -1000.f : w.city.groundHeight(p.pos.x, p.pos.z);
        float ground = w.col.supportHeight(p.pos.x, p.pos.z, 0.3f, p.pos.y + 0.55f, cityGround);
        if (p.pos.y <= ground) {
            if (p.vel.y < -15.f) { p.health -= (-p.vel.y - 15.f) * 6.f; w.sound(SoundType::Crash, p.pos, 0.4f); }
            if (p.parachute) {
                w.post("@skyline_spotter", std::string("Somebody just parachuted into ") + districtName(w.city.districtAt(p.pos.x, p.pos.z)) + "!");
            }
            p.freefall = p.parachute = false;
            p.pos.y = ground; p.vel.y = 0; p.onGround = true;
        } else p.onGround = p.pos.y - ground < 0.08f;
        if (p.pos.y < -30.f) p.health = 0;
    }
    Vec3 np = p.pos;
    w.col.pushCircle(np, 0.35f, p.pos.y + 0.35f, p.pos.y + 1.8f);
    p.pos.x = np.x; p.pos.z = np.z;
    // Vehicles are solid for people on foot.
    for (const Vehicle& v : w.vehicles) {
        if (!v.active || dist2XZ(v.pos, p.pos) > 100.f || std::fabs(v.pos.y - p.pos.y) > 2.f) continue;
        Vec3 cs[4]; float rad;
        int n = vehicleCircles(v, cs, rad);
        for (int i = 0; i < n; i++) {
            Vec3 d = p.pos - cs[i]; d.y = 0;
            float dl = length(d), m = rad + 0.35f;
            if (dl < m && dl > 1e-4f) p.pos += d / dl * (m - dl);
        }
    }
    if (p.inPenthouse) {
        const Penthouse& ph = w.city.penthouse;
        p.pos.x = clampf(p.pos.x, ph.center.x - ph.halfSize, ph.center.x + ph.halfSize);
        p.pos.z = clampf(p.pos.z, ph.center.z - ph.halfSize, ph.center.z + ph.halfSize);
    }
    float hs = std::sqrt(p.vel.x * p.vel.x + p.vel.z * p.vel.z);
    p.moveAmount = hs / 4.f;
    p.anim += dt * hs * 2.6f;
    if (p.onGround && hs > 1.f) {
        footstepTimer_ -= dt * hs;
        if (footstepTimer_ <= 0) { w.sound(SoundType::Footstep, p.pos, sprint ? 0.5f : 0.3f); footstepTimer_ = 2.4f; }
    }
    if (water && !p.swimming) w.sound(SoundType::Splash, p.pos, 0.8f);
}

void Game::updatePlayerVehicle(float dt, const Controls& c) {
    World& w = world;
    Player& p = w.player;
    Vehicle& v = w.vehicles[p.vehicle];
    if (gAutoDrive) aiDriveRoad(w, v, dt, 22.f, true, nullptr);
    else {
        v.ctl.throttle = c.throttle; v.ctl.brake = c.brake; v.ctl.steer = c.steer;
        v.ctl.handbrake = c.handbrake; v.ctl.lift = clampf(c.lift, -1.f, 1.f); v.ctl.horn = c.horn;
        if (v.spec().kind == VehicleKind::Heli) v.ctl.handbrake = false;
    }
    static float hornT = 0;
    hornT -= dt;
    if (c.horn && hornT <= 0) { w.sound(SoundType::Horn, v.pos, 0.9f); hornT = 0.5f; }
    v.lightsOn = w.env.night() > 0.45f || w.env.rain > 0.4f || w.env.fog > 0.5f;
    if (v.cls == VehicleClass::Police && c.horn) v.sirenOn = true;
    p.pos = v.pos;
    p.speedometer = v.speed();
    if (v.lastImpact > 16.f) {
        p.health -= (v.lastImpact - 16.f) * 2.5f;
        if (v.spec().kind == VehicleKind::Bike && v.lastImpact > 12.f) {
            v.lastImpact = 0;
            tryEnterExit();
            p.vel = v.vel * 0.5f + Vec3(0, 4, 0);
            return;
        }
        v.lastImpact = 0;
    }
    if (v.destroyed && !v.sinking) { p.health = 0; }
    if (v.sinking && v.sinkTimer > 1.2f) { tryEnterExit(); w.notify("YOUR VEHICLE IS SINKING - SWIM!"); }
    if (c.radio) {
        w.radioStation = (w.radioStation + 1) % Audio::stationCount();
        p.radioToastTimer = 3.f;
    }
}

void Game::tryEnterExit() {
    World& w = world;
    Player& p = w.player;
    if (p.vehicle >= 0) {
        Vehicle& v = w.vehicles[p.vehicle];
        Vec3 left = -v.right();
        p.pos = v.pos + left * (v.spec().width * 0.5f + 0.9f);
        if (v.spec().kind == VehicleKind::Heli) p.pos.y = v.pos.y + 0.3f;
        Vec3 test = p.pos;
        if (w.col.pushCircle(test, 0.35f, p.pos.y + 0.3f, p.pos.y + 1.8f)) p.pos = v.pos + v.right() * (v.spec().width * 0.5f + 0.9f);
        p.vel = v.spec().kind == VehicleKind::Heli ? v.vel : Vec3();
        p.yaw = v.yaw;
        v.driver = Driver::None;
        v.ctl = VehicleControls();
        p.vehicle = -1;
        w.sound(SoundType::Door, v.pos, 0.6f);
        return;
    }
    if (p.inPenthouse) return;
    int best = -1; float bd = 1e9f;
    for (size_t i = 0; i < w.vehicles.size(); i++) {
        const Vehicle& v = w.vehicles[i];
        if (!v.active || v.destroyed || v.sinking) continue;
        if (std::fabs(v.pos.y - p.pos.y) > 3.f) continue;
        Vec3 cs[4]; float rad;
        int n = vehicleCircles(v, cs, rad);
        float d = 1e9f;
        for (int k = 0; k < n; k++) d = std::min(d, distXZ(cs[k], p.pos) - rad);
        float reach = v.spec().kind == VehicleKind::Boat ? 3.5f : v.spec().kind == VehicleKind::Heli ? 3.0f : 2.0f;
        if (d < reach && d < bd) { bd = d; best = (int)i; }
    }
    if (best < 0) return;
    Vehicle& v = w.vehicles[best];
    if (v.driver == Driver::Traffic || v.driver == Driver::Police || v.driver == Driver::Emergency) {
        bool cop = v.driver == Driver::Police;
        int ped = w.spawnPed(cop ? PedType::Police : PedType::Resident, v.pos - v.right() * (v.spec().width * 0.5f + 1.f), v.yaw);
        if (ped >= 0) { w.peds[ped].state = PedState::Flee; w.peds[ped].fearFrom = p.pos; w.peds[ped].stateTimer = 6.f; w.peds[ped].line = 1000 + 2; w.peds[ped].lineTimer = 2.f; }
        reportCrime(w, v.pos, cop ? 3.f : 1.5f, true, cop ? "STOLE A POLICE CAR" : "CARJACKING");
    } else if (v.parked && !v.persistent) {
        reportCrime(w, v.pos, 0.8f, false, "CAR THEFT");
    }
    v.driver = Driver::Player;
    v.parked = false;
    v.sirenOn = false;
    v.ctl = VehicleControls();
    p.vehicle = best;
    p.aiming = false;
    w.sound(SoundType::Door, v.pos, 0.6f);
    if (w.radioStation > 0) p.radioToastTimer = 3.f;
}

void Game::shoot() {
    World& w = world;
    Player& p = w.player;
    if (p.fireCooldown > 0 || p.vehicle >= 0 || p.swimming || p.inPenthouse) return;
    if (p.ammo <= 0) { w.help("OUT OF AMMO - VISIT COASTLINE SPORTING (A)", 2.f); return; }
    p.fireCooldown = 0.28f;
    p.ammo--;
    p.lastShotTime = w.time;
    p.yaw = p.camYaw;
    Vec3 hand = p.pos + Vec3(0, 1.45f, 0) + forwardFromYaw(p.yaw) * 0.75f + rightFromYaw(p.yaw) * 0.27f;
    Vec3 o = w.camPos, d = normalize(w.camFwd);
    float minT = length(hand - o) - 0.3f;
    float best = 150.f;
    RayHit hit;
    if (w.col.raycast(o, d, best, hit)) best = hit.t;
    int hitPed = -1, hitVeh = -1;
    auto raySphere = [&](const Vec3& c, float r, float& t) {
        Vec3 oc = o - c;
        float b = dot(oc, d), cc = dot(oc, oc) - r * r;
        float disc = b * b - cc;
        if (disc < 0) return false;
        t = -b - std::sqrt(disc);
        return t > minT;
    };
    for (size_t i = 0; i < w.peds.size(); i++) {
        const Ped& pd = w.peds[i];
        if (!pd.active || pd.state == PedState::InVehicle || !pd.alive()) continue;
        float t;
        if ((raySphere(pd.pos + Vec3(0, 1.1f, 0), 0.45f, t) || raySphere(pd.pos + Vec3(0, 1.72f, 0), 0.22f, t)) && t < best) { best = t; hitPed = (int)i; hitVeh = -1; }
    }
    for (size_t i = 0; i < w.vehicles.size(); i++) {
        const Vehicle& v = w.vehicles[i];
        if (!v.active) continue;
        Vec3 cs[4]; float rad;
        int n = vehicleCircles(v, cs, rad);
        for (int k = 0; k < n; k++) {
            float t;
            if (raySphere(cs[k] + Vec3(0, v.spec().height * 0.5f, 0), rad, t) && t < best) { best = t; hitVeh = (int)i; hitPed = -1; }
        }
    }
    int hitAnimal = -1;
    for (size_t i = 0; i < w.animals.size(); i++) {
        const Animal& a = w.animals[i];
        if (!a.active || a.health <= 0) continue;
        float t;
        bool gator = a.type == AnimalType::Alligator;
        if (raySphere(a.pos + Vec3(0, gator ? 0.3f : 0.f, 0), gator ? 0.8f : 0.4f, t) && t < best) { best = t; hitAnimal = (int)i; hitPed = -1; hitVeh = -1; }
    }
    if (hitAnimal >= 0) {
        Animal& a = w.animals[hitAnimal];
        a.health -= 60.f;
        if (a.type != AnimalType::Alligator) {
            for (int i = 0; i < 8; i++) w.emit(a.pos, Vec3(w.rng.range(-2, 2), w.rng.range(-1, 2), w.rng.range(-2, 2)), Vec3(0.9f, 0.9f, 0.9f), 1.2f, 0.06f, false, 2.f);
            a.active = false;
        }
    }
    Vec3 impact = o + d * best;
    w.sound(SoundType::Gunshot, hand, 1.f);
    w.emit(hand, d * 3.f, Vec3(5.f, 3.8f, 1.5f), 0.05f, 0.22f, true);
    for (float t = 4.f; t < best; t += 6.f) w.emit(o + d * t, d * 60.f, Vec3(3.f, 2.6f, 1.2f), 0.04f, 0.05f, true);
    for (int i = 0; i < 6; i++) w.emit(impact - d * 0.1f, Vec3(w.rng.range(-2, 2), w.rng.range(0, 3), w.rng.range(-2, 2)), Vec3(3.f, 2.5f, 1.f), 0.25f, 0.06f, true, 9.8f);
    if (hitPed >= 0) {
        Ped& pd = w.peds[hitPed];
        pd.health -= 60.f;
        w.sound(SoundType::Scream, pd.pos, 0.8f);
        for (int i = 0; i < 5; i++) w.emit(impact, Vec3(w.rng.range(-1, 1), w.rng.range(0, 2), w.rng.range(-1, 1)), Vec3(0.5f, 0.02f, 0.02f), 0.5f, 0.08f, false, 9.8f);
        bool cop = pd.type == PedType::Police;
        if (pd.health <= 0) {
            pd.state = PedState::Dead; pd.deadTimer = 0; pd.vel = d * 2.f;
            reportCrime(w, pd.pos, cop ? 6.f : 3.f, true, cop ? "KILLED AN OFFICER" : "MURDER");
            if (!cop && w.rng.chance(0.5f)) { int cash = w.rng.irange(5, 60); w.addMoney(cash); w.notify("PICKED UP $" + std::to_string(cash)); }
        } else {
            pd.state = PedState::Flee; pd.fearFrom = p.pos; pd.stateTimer = 8.f;
            reportCrime(w, pd.pos, cop ? 4.f : 1.5f, true, cop ? "SHOT AN OFFICER" : "ASSAULT");
        }
    } else if (hitVeh >= 0) {
        Vehicle& v = w.vehicles[hitVeh];
        v.health -= 70.f;
        if (v.health <= 0 && !v.destroyed) { v.destroyed = true; w.explosion(v.pos + Vec3(0, 1, 0)); reportCrime(w, v.pos, 2.f, true, "DESTROYED A VEHICLE"); }
        if (v.driver == Driver::Traffic && w.rng.chance(0.5f)) {
            v.driver = Driver::None;
            int ped = w.spawnPed(PedType::Resident, v.pos - v.right() * (v.spec().width * 0.5f + 1.f), v.yaw);
            if (ped >= 0) { w.peds[ped].state = PedState::Flee; w.peds[ped].fearFrom = p.pos; w.peds[ped].stateTimer = 8.f; }
        }
        if (v.driver == Driver::Police) addHeatDirect(w, 1.f);
    }
    if (crimeShotCooldown_ <= 0) { reportCrime(w, p.pos, 0.9f, true, "SHOTS FIRED"); crimeShotCooldown_ = 4.f; }
}

void Game::interactions(const Controls& c) {
    World& w = world;
    Player& p = w.player;
    if (p.life != LifeState::Alive) return;
    // Don't steal the interact key from mission starts / dialogue.
    if (w.missions.active >= 0 && w.missions.defs[w.missions.active].objs[w.missions.step].type == ObjType::Talk) return;
    for (int i = 0; i < (int)w.missions.defs.size(); i++)
        if (w.missions.active < 0 && w.missions.available(i, w) && distXZ(p.pos, w.missions.defs[i].start) < 3.5f && p.vehicle < 0) return;
    bool E = c.interact;
    auto prompt = [&](const std::string& s) { w.help(s); };
    if (p.inPenthouse) {
        const Penthouse& ph = w.city.penthouse;
        if (distXZ(p.pos, ph.elevatorTop) < 2.5f) {
            prompt("PRESS E: ELEVATOR DOWN");
            if (E) { p.inPenthouse = false; respawnAt(ph.elevatorBottom + Vec3(1.5f, 0, 0)); }
        } else if (distXZ(p.pos, ph.bedPos) < 3.0f) {
            prompt("PRESS E: SLEEP UNTIL MORNING AND SAVE");
            if (E) {
                if (w.env.hours > 8.f) w.env.day++;
                w.env.hours = 8.f;
                p.health = 100;
                doSave();
            }
        }
        return;
    }
    if (p.vehicle >= 0) {
        Vehicle& v = w.vehicles[p.vehicle];
        if (v.spec().kind != VehicleKind::Car && v.spec().kind != VehicleKind::Bike) return;
        const POI* g = w.city.nearestPOI(POIType::Garage, v.pos);
        if (g && distXZ(v.pos, g->spawnPos) < 12.f) {
            int cost = 600 * (v.engineLevel + 1);
            bool needsWork = v.health < 950.f || w.wanted.stars > 0;
            if (needsWork) prompt("PRESS E: REPAIR + RESPRAY $150 (CLEARS HEAT IF UNSEEN)");
            else if (v.engineLevel < 3) prompt("PRESS E: ENGINE UPGRADE LV" + std::to_string(v.engineLevel + 1) + " $" + std::to_string(cost));
            else prompt("DEX: THIS ENGINE IS MAXED OUT.");
            if (E) {
                if (needsWork && p.money >= 150) {
                    p.money -= 150; v.health = 1000; for (float& dd : v.dent) dd = 0;
                    v.color = randomCarColor(w.rng);
                    if (w.wanted.stars > 0 && !w.wanted.seenNow) { clearWanted(w); w.notify("FRESH PAINT. THE COPS LOST YOUR DESCRIPTION."); }
                    w.sound(SoundType::Cash, v.pos, 0.8f);
                } else if (!needsWork && v.engineLevel < 3 && p.money >= cost) {
                    p.money -= cost; v.engineLevel++;
                    w.notify("ENGINE UPGRADED TO LEVEL " + std::to_string(v.engineLevel));
                    w.sound(SoundType::Cash, v.pos, 0.8f);
                } else w.notify("NOT ENOUGH MONEY");
            }
            return;
        }
        const POI* gas = w.city.nearestPOI(POIType::GasStation, v.pos);
        if (gas && distXZ(v.pos, gas->spawnPos) < 12.f) {
            prompt("PRESS E: REFUEL + QUICK FIX $25");
            if (E && p.money >= 25) { p.money -= 25; v.health = std::min(1000.f, v.health + 300.f); w.sound(SoundType::Cash, v.pos, 0.6f); }
        }
        return;
    }
    // Hold-ups: keep aiming at a shop clerk until they empty the register.
    bool robbing = false;
    for (size_t k = 0; k < w.city.pois.size(); k++) {
        const POI& poi = w.city.pois[k];
        bool shop = poi.type == POIType::ClothingStore || poi.type == POIType::Restaurant || poi.type == POIType::Diner || poi.type == POIType::GunShop || poi.type == POIType::GasStation;
        if (!shop || distXZ(p.pos, poi.pos) > 8.f) continue;
        Ped* clerk = nullptr;
        for (Ped& pd : w.peds) if (pd.active && pd.alive() && pd.type == PedType::Shopkeeper && pd.partner == -100 - (int)k) clerk = &pd;
        if (!clerk || w.poiCooldown[k] > 0) continue;
        if (!p.aiming || p.ammo <= 0) { if (distXZ(p.pos, poi.pos) < 5.f) prompt("AIM AT THE CLERK TO ROB THE REGISTER"); continue; }
        Vec3 to = normalize(clerk->pos - p.pos);
        if (dot(to, forwardFromYaw(p.camYaw)) < 0.85f) continue;
        robbing = true;
        clerk->state = PedState::Cower; clerk->stateTimer = 3.f;
        p.robProgress += 1.f / 60.f;
        prompt("KEEP AIMING... THE CLERK IS EMPTYING THE REGISTER");
        if (p.robProgress >= 4.f) {
            int cash = 150 + w.rng.irange(0, 450);
            w.dropCash(clerk->pos + forwardFromYaw(clerk->yaw) * 0.8f + Vec3(0, 0.1f, 0), cash);
            reportCrime(w, poi.pos, 3.5f, true, "ARMED ROBBERY");
            w.post("@solmar_scanner", "Armed robbery reported at " + poi.name + ". Suspect still nearby.");
            w.poiCooldown[k] = 300.f;
            p.robProgress = 0;
        }
    }
    if (!robbing) p.robProgress = std::max(0.f, p.robProgress - 2.f / 60.f);
    for (const POI& poi : w.city.pois) {
        if (distXZ(p.pos, poi.pos) > 2.4f || std::fabs(p.pos.y - poi.pos.y) > 3.f) continue;
        switch (poi.type) {
            case POIType::Motel:
                prompt("PRESS E: SAVE GAME (SEABREEZE MOTEL)");
                if (E) { p.health = std::max(p.health, 100.f); doSave(); }
                break;
            case POIType::Penthouse:
                if (!p.ownsPenthouse) {
                    prompt("PRESS E: BUY BAYVIEW TOWER PENTHOUSE $5,000");
                    if (E) {
                        if (p.money >= 5000) { p.money -= 5000; p.ownsPenthouse = true; w.big("PROPERTY ACQUIRED", Vec3(0.4f, 1.f, 0.6f)); w.sound(SoundType::MissionPass, p.pos); w.post("@bayview_living", "The Bayview penthouse finally sold. Who is the new owner?"); }
                        else w.notify("YOU NEED $5,000");
                    }
                } else {
                    prompt("PRESS E: ELEVATOR TO PENTHOUSE");
                    if (E) { p.inPenthouse = true; respawnAt(w.city.penthouse.elevatorTop + Vec3(-2.f, 0, 0)); }
                }
                break;
            case POIType::ClothingStore:
                prompt("PRESS E: NEW OUTFIT $60");
                if (E) {
                    if (p.money >= 60) { p.money -= 60; p.outfitIndex = (p.outfitIndex + 1) % 8; p.outfit = makeOutfit(p.outfitIndex); w.sound(SoundType::Cash, p.pos, 0.6f); }
                    else w.notify("NOT ENOUGH MONEY");
                }
                break;
            case POIType::Restaurant: case POIType::Diner:
                prompt("PRESS E: EAT $15 (RESTORES HEALTH)");
                if (E && p.money >= 15) { p.money -= 15; p.health = 100; w.sound(SoundType::Pickup, p.pos, 0.7f); }
                break;
            case POIType::GunShop:
                prompt("PRESS E: 24 ROUNDS + BODY ARMOR $120");
                if (E) {
                    if (p.money >= 120) { p.money -= 120; p.ammo = std::min(240, p.ammo + 24); p.armor = 100; w.sound(SoundType::Cash, p.pos, 0.6f); }
                    else w.notify("NOT ENOUGH MONEY");
                }
                break;
            case POIType::Hospital:
                prompt("PRESS E: TREATMENT $50");
                if (E && p.money >= 50) { p.money -= 50; p.health = 100; }
                break;
            case POIType::Nightclub: {
                bool open = w.env.hours >= 20.f || w.env.hours < 4.f;
                prompt(open ? "PRESS E: DANCE THE NIGHT AWAY (+2 HOURS)" : "CLUB PULSE - OPENS AT 20:00");
                if (E && open) { w.env.hours = std::fmod(w.env.hours + 2.f, 24.f); w.notify("THE DJ WAS INCREDIBLE."); }
            } break;
            case POIType::Helipad: prompt("SOLMAR HELI TOURS: TAKE THE HELICOPTER (F)"); break;
            case POIType::Marina: prompt("KEYSTONE MARINA: TAKE A BOAT (F)"); break;
            default: break;
        }
    }
}

void Game::respawnAt(const Vec3& pos) {
    World& w = world;
    w.player.pos = pos;
    w.player.vel = Vec3();
    w.player.onGround = true;
}

void Game::handleLifeState(float dt) {
    World& w = world;
    Player& p = w.player;
    p.fireCooldown = std::max(0.f, p.fireCooldown - dt);
    if (p.life == LifeState::Alive && p.health <= 0) {
        p.life = LifeState::Dead;
        p.lifeTimer = 0;
        if (p.vehicle >= 0) tryEnterExit();
        w.sound(SoundType::MissionFail, p.pos, 0.8f);
    }
    if (p.life == LifeState::Alive) {
        if (p.health < 100.f && p.health > 0 && w.time - p.lastCrimeTime > 8.f && p.health < 30.f) p.health += dt * 0.5f;
        return;
    }
    p.lifeTimer += dt;
    if (p.vehicle >= 0) tryEnterExit();
    if (p.lifeTimer > 4.5f) {
        bool dead = p.life == LifeState::Dead;
        const POI* poi = w.city.nearestPOI(dead ? POIType::Hospital : POIType::PoliceStation, p.pos);
        int fee = dead ? std::min(p.money, 200) : std::min(p.money, std::max(100, p.money / 10));
        p.money -= fee;
        if (!dead) p.ammo = 0;
        clearWanted(w);
        p.inPenthouse = false;
        p.life = LifeState::Alive;
        p.health = 100; p.armor = 0;
        respawnAt(poi ? poi->pos + Vec3(1.5f, 0, 0) : w.city.playerStart);
        w.notify(dead ? "HOSPITAL BILL: $" + std::to_string(fee) : "LEGAL FEES: $" + std::to_string(fee) + "  (WEAPONS CONFISCATED)");
        for (Ped& pd : w.peds) if (pd.type == PedType::Police) pd.active = false;
    }
}

void Game::manageAmbientVehicles() {
    World& w = world;
    Vec3 pp = w.playerPos();
    // Parked cars on driveways near the player.
    for (size_t i = 0; i < w.city.parking.size(); i++) {
        const ParkSpot& s = w.city.parking[i];
        float d = distXZ(s.pos, pp);
        int& st = spotState_[i];
        if (st == 0 && d < 140.f && d > 40.f) {
            st = 1;
            if (hashf((uint32_t)i * 2654435761u ^ w.city.seed) < 0.45f) {
                Rng r((uint64_t)i * 977 + 13);
                VehicleClass cls = pickTrafficClass(s.district, r, 12.f);
                if (cls == VehicleClass::Bus || cls == VehicleClass::Truck || cls == VehicleClass::Taxi) cls = VehicleClass::Sedan;
                int id = w.spawnVehicle(cls, s.pos, s.yaw, Driver::None);
                if (id >= 0) w.vehicles[id].color = randomCarColor(r);
            }
        } else if (st == 1 && d > 220.f) st = 0;
    }
    // Helicopter at the helipad, speedboat at the marina.
    auto keep = [&](int& id, VehicleClass cls, const Vec3& pos, float yaw) {
        bool ok = id >= 0 && w.vehicles[id].active && !w.vehicles[id].destroyed && w.vehicles[id].cls == cls;
        if (!ok && distXZ(pos, pp) < 300.f && distXZ(pos, pp) > 60.f) {
            id = w.spawnVehicle(cls, pos, yaw, Driver::None);
            if (id >= 0) w.vehicles[id].persistent = true;
        }
        if (ok && w.player.vehicle != id && distXZ(w.vehicles[id].pos, pp) > 600.f) { w.vehicles[id].active = false; id = -1; }
    };
    keep(heliId_, VehicleClass::Helicopter, w.city.heliSpawn, 0);
    keep(boatId_, VehicleClass::Boat, w.city.boatSpawn + Vec3(0, 0, -12.f), w.city.boatSpawnYaw);
}

void Game::updateSimulation(float dt, const Controls& c) {
    World& w = world;
    w.time += dt;
    w.env.update(dt, w.rng);
    crimeShotCooldown_ = std::max(0.f, crimeShotCooldown_ - dt);
    Player& p = w.player;
    if (p.life == LifeState::Alive) {
        if (p.vehicle >= 0) updatePlayerVehicle(dt, c);
        else updatePlayerOnFoot(dt, c);
        if (c.enterExit && p.life == LifeState::Alive) tryEnterExit();
        if (c.fire && p.vehicle < 0) shoot();
        interactions(c);
    }
    handleLifeState(dt);
    manageAmbientVehicles();
    updateTraffic(w, dt);
    updatePolice(w, dt);
    for (Vehicle& v : w.vehicles) if (v.active) stepVehiclePhysics(v, w, dt);
    resolveVehicleCollisions(w);
    if (p.vehicle >= 0) p.pos = w.vehicles[p.vehicle].pos;
    updatePedestrians(w, dt);
    updateWildlife(w, dt);
    if (c.cinematic) { w.cinematic = !w.cinematic; w.notify(w.cinematic ? "CINEMATIC CAMERA ON" : "CINEMATIC CAMERA OFF", 1.5f); }
    for (float& cd : w.poiCooldown) cd = std::max(0.f, cd - dt);
    // Armored trucks break open once badly damaged and spill cash.
    for (Vehicle& v : w.vehicles) {
        if (!v.active || v.cls != VehicleClass::Armored || v.looted) continue;
        if (v.health < 520.f || v.destroyed) {
            v.looted = true;
            if (w.playerVehicle() != &v) { v.driver = Driver::None; v.ctl = VehicleControls(); v.ctl.brake = 1; }
            for (int i = 0; i < 3; i++)
                w.dropCash(v.pos - v.forward() * (v.spec().length * 0.5f + 1.2f + i * 0.9f) + v.right() * w.rng.range(-1.f, 1.f), w.rng.irange(400, 900));
            reportCrime(w, v.pos, 4.f, true, "ARMORED TRUCK HEIST");
            w.post("@coralina_news", std::string("BREAKING: cash truck hit in ") + districtName(w.city.districtAt(v.pos.x, v.pos.z)) + ".");
        }
    }
    for (Pickup& k : w.pickups) {
        if (!k.active) continue;
        k.life -= dt;
        if (k.life <= 0) { k.active = false; continue; }
        Vec3 pp2 = w.playerPos();
        if (distXZ(k.pos, pp2) < (p.vehicle >= 0 ? 3.f : 1.5f) && std::fabs(k.pos.y - pp2.y) < 3.f && p.life == LifeState::Alive) {
            w.addMoney(k.cash);
            w.notify("PICKED UP $" + std::to_string(k.cash), 2.f);
            w.sound(SoundType::Pickup, k.pos, 1.f);
            k.active = false;
        }
    }
    if (w.wanted.stars >= 3 && w.wanted.stars > w.peakStarsPosted) {
        w.post("@solmar_scanner", std::string(w.wanted.stars >= 5 ? "Every unit in the city is chasing someone through " : "Police chase moving through ") + districtName(w.city.districtAt(w.playerPos().x, w.playerPos().z)) + "!");
        w.peakStarsPosted = w.wanted.stars;
    }
    if (w.wanted.stars == 0) w.peakStarsPosted = 0;
    w.missions.result.timer -= dt;
    for (FeedPost& fpst : w.feed) fpst.timer -= dt;
    while (!w.feed.empty() && w.feed.front().timer <= 0) w.feed.pop_front();
    w.missions.update(w, dt, c.interact, c.taxi);
    for (Particle& pt : w.particles) {
        pt.life -= dt;
        pt.vel.y -= pt.gravity * dt;
        pt.pos += pt.vel * dt;
    }
    w.particles.erase(std::remove_if(w.particles.begin(), w.particles.end(), [](const Particle& q) { return q.life <= 0; }), w.particles.end());
    for (Notification& n : w.notes) n.timer -= dt;
    while (!w.notes.empty() && w.notes.front().timer <= 0) w.notes.pop_front();
    w.bigTextTimer -= dt; w.subtitleTimer -= dt; w.helpTimer -= dt; w.districtToast -= dt;
    p.radioToastTimer -= dt;
    District d = w.city.districtAt(w.playerPos().x, w.playerPos().z);
    if (d != w.lastDistrict) { w.lastDistrict = d; w.districtToast = 3.f; }
}

// ---------------------------------------------------------------------------------------------
static float gFov = 62.f;

void Game::updateCamera(float dt, const Controls& c) {
    World& w = world;
    Player& p = w.player;
    float sens = 0.0026f * w.settings.mouseSensitivity;
    if (std::fabs(c.lookX) + std::fabs(c.lookY) > 0.5f || std::fabs(c.padLookX) + std::fabs(c.padLookY) > 0.05f) camLookTimer_ = 1.6f;
    camLookTimer_ -= dt;
    float padRate = 3.2f * w.settings.mouseSensitivity * (p.aiming ? 0.45f : 1.f);  // rad/s at full tilt
    p.camYaw = wrapAngle(p.camYaw - c.lookX * sens - c.padLookX * padRate * dt);
    p.camPitch = clampf(p.camPitch - (c.lookY * sens + c.padLookY * padRate * 0.7f * dt) * (w.settings.invertY ? -1.f : 1.f), -1.25f, 0.7f);
    // Gentle aim assist for controllers: pull towards the nearest person close to the crosshair.
    if (c.gamepad && p.aiming && p.vehicle < 0) {
        float bestAng = 0.14f; Vec3 bestDir;
        for (const Ped& pd : w.peds) {
            if (!pd.active || !pd.alive() || pd.state == PedState::InVehicle) continue;
            Vec3 to = pd.pos + Vec3(0, 1.2f, 0) - w.camPos;
            float d = length(to);
            if (d > 45.f || d < 1.f) continue;
            float ang = std::acos(clampf(dot(to / d, w.camFwd), -1.f, 1.f));
            if (ang < bestAng) { bestAng = ang; bestDir = to / d; }
        }
        if (bestAng < 0.14f) {
            float targetYaw = std::atan2(bestDir.x, bestDir.z);
            p.camYaw = wrapAngle(p.camYaw + clampf(wrapAngle(targetYaw - p.camYaw), -1.2f * dt, 1.2f * dt));
        }
    }
    if (c.camToggle) p.firstPerson = !p.firstPerson;
    Vec3 target, eye;
    float fov = 62.f;
    if (screen_ == Screen::Intro) {  // opening fly-in: from over the Gulf to the Sunrise Diner
        float t = smoothstepf(0.f, 1.f, hudCtx_.introTime / 13.f);
        Vec3 s0(2650, 170, 900), s1 = w.city.playerStart + Vec3(28, 9, -26);
        Vec3 l0(1450, 50, 1250), l1 = w.city.playerStart + Vec3(0, 2, 0);
        eye = lerp(s0, s1, t) + Vec3(0, std::sin(t * PI) * 40.f, 0);
        target = lerp(l0, l1, smoothstepf(0.3f, 1.f, t));
        w.camPos = eye; w.camFwd = normalize(target - eye); gFov = 50.f;
        return;
    }
    if (screen_ == Screen::Title || screen_ == Screen::Credits || (screen_ == Screen::Settings && settingsReturn_ == Screen::Title)) {
        float a = w.time * 0.05f;
        target = w.city.playerStart + Vec3(0, 6, 0);
        eye = target + Vec3(std::sin(a) * 55.f, 22.f, std::cos(a) * 55.f);
        w.camPos = eye; w.camFwd = normalize(target - eye); gFov = 60.f;
        return;
    }
    if (w.cinematic && p.life == LifeState::Alive) {
        // Film-style shots that cut every 6 seconds (letterboxed in the HUD).
        Vec3 base = w.playerPos();
        Vec3 f = p.vehicle >= 0 ? w.vehicles[p.vehicle].forward() : forwardFromYaw(p.yaw);
        Vec3 r = rightFromYaw(yawFromDir(f));
        float L = p.vehicle >= 0 ? w.vehicles[p.vehicle].spec().length : 1.f;
        int shot = (int)(w.time / 6.f) % 4;
        float t = std::fmod(w.time, 6.f) / 6.f;
        Vec3 look = base + Vec3(0, p.vehicle >= 0 ? 1.0f : 1.4f, 0);
        switch (shot) {
            case 0: eye = base + r * (L + 4.f) + f * lerpf(L, -L, t) + Vec3(0, 0.8f, 0); break;
            case 1: eye = base + f * (L * 1.6f + 6.f) + r * 1.5f + Vec3(0, 0.5f, 0); break;
            case 2: eye = base - f * (L + 10.f) + Vec3(0, 7.f + 3.f * t, 0); break;
            default: eye = base - f * (L + 5.f) - r * 3.5f + Vec3(0, 1.3f, 0); break;
        }
        RayHit h;
        Vec3 dir = eye - look;
        float dl = length(dir);
        if (w.col.raycast(look, dir, dl, h)) eye = look + normalize(dir) * std::max(1.0f, h.t - 0.3f);
        w.camPos = eye; w.camFwd = normalize(look - eye);
        gFov = lerpf(gFov, 42.f, 1.f - std::exp(-dt * 4.f));
        return;
    }
    if (p.vehicle >= 0) {
        Vehicle& v = w.vehicles[p.vehicle];
        const VehicleSpec& s = v.spec();
        float sp = v.speed();
        if (camLookTimer_ <= 0 && (sp > 2.f || s.kind == VehicleKind::Heli)) {
            float follow = yawFromDir(v.forward());
            if (v.forwardSpeed() < -3.f && s.kind != VehicleKind::Heli) follow = wrapAngle(follow + PI);
            p.camYaw = wrapAngle(p.camYaw + wrapAngle(follow - p.camYaw) * (1.f - std::exp(-dt * 2.5f)));
            p.camPitch = lerpf(p.camPitch, s.kind == VehicleKind::Heli ? -0.3f : -0.16f, 1.f - std::exp(-dt * 1.5f));
        }
        Vec3 dir(std::sin(p.camYaw) * std::cos(p.camPitch), std::sin(p.camPitch), std::cos(p.camYaw) * std::cos(p.camPitch));
        if (p.firstPerson && s.kind == VehicleKind::Car) {
            Mat3 R = Mat3::rotY(v.yaw) * Mat3::rotX(v.pitch) * Mat3::rotZ(v.roll);
            float lowH = s.height * 0.45f;
            eye = v.pos + R * Vec3(s.width * 0.22f, 0.32f + lowH + 0.62f, -s.length * 0.08f);
            if (camLookTimer_ <= 0) p.camYaw = wrapAngle(p.camYaw + wrapAngle(v.yaw - p.camYaw) * (1.f - std::exp(-dt * 8.f)));
            dir = Vec3(std::sin(p.camYaw) * std::cos(p.camPitch), std::sin(p.camPitch), std::cos(p.camYaw) * std::cos(p.camPitch));
            target = eye + dir;
            fov = 70.f;
        } else {
            float dist = s.kind == VehicleKind::Heli ? 17.f : s.length * 1.15f + 3.8f;
            target = v.pos + Vec3(0, s.height * 0.75f + 0.7f, 0);
            eye = target - dir * dist;
            RayHit h;
            if (w.col.raycast(target, -dir, dist, h)) eye = target - dir * std::max(1.0f, h.t - 0.4f);
            float gy = w.city.groundHeight(eye.x, eye.z) + 0.4f;
            if (eye.y < gy) eye.y = gy;
            fov = 62.f + clampf(sp * 0.35f, 0.f, 16.f);
        }
    } else {
        Vec3 dir(std::sin(p.camYaw) * std::cos(p.camPitch), std::sin(p.camPitch), std::cos(p.camYaw) * std::cos(p.camPitch));
        float eyeH = p.swimming ? 0.6f : 1.65f;
        if (p.life == LifeState::Dead) {
            target = p.pos + Vec3(0, 0.5f, 0);
            eye = target + Vec3(0, 6.f + p.lifeTimer, 0.01f) - dir * 2.f;
        } else if (p.firstPerson) {
            eye = p.pos + Vec3(0, eyeH, 0) + forwardFromYaw(p.camYaw) * 0.15f;
            target = eye + dir;
            fov = 70.f;
        } else {
            target = p.pos + Vec3(0, eyeH + (p.parachute ? 3.f : 0.f), 0);
            float dist = p.aiming ? 2.3f : p.parachute ? 11.f : p.freefall ? 6.f : 4.6f;
            Vec3 shoulder = rightFromYaw(p.camYaw) * (p.aiming ? 0.6f : 0.35f);
            target += shoulder;
            eye = target - dir * dist;
            RayHit h;
            if (w.col.raycast(target, -dir, dist, h)) eye = target - dir * std::max(0.5f, h.t - 0.3f);
            if (p.aiming) fov = 52.f;
        }
    }
    if (!p.inPenthouse) eye.y = std::max(eye.y, w.city.groundHeight(eye.x, eye.z) + 0.35f);  // never below terrain
    w.camPos = eye;
    w.camFwd = normalize(target - eye);
    gFov = lerpf(gFov, fov, 1.f - std::exp(-dt * 4.f));
}

// ---------------------------------------------------------------------------------------------
static void markerBeam(std::vector<BoxInstance>& dyn, const Vec3& p, const Vec3& col, float radius, float time, float height = 40.f) {
    dyn.push_back(makeBox(p + Vec3(0, height * 0.5f, 0), Vec3(0.35f, height, 0.35f), time * 0.5f, Vec4(col.x, col.y, col.z, matCode(MAT_EMISSIVE))));
    int n = 10;
    for (int i = 0; i < n; i++) {
        float a = time * 0.8f + i * TAU / n;
        Vec3 q = p + Vec3(std::sin(a) * radius, 0.25f, std::cos(a) * radius);
        dyn.push_back(makeBox(q, Vec3(0.5f, 0.12f, 0.5f), a, Vec4(col.x * 1.4f, col.y * 1.4f, col.z * 1.4f, matCode(MAT_EMISSIVE))));
    }
}

void Game::buildFrame(FrameParams& fp, std::vector<BoxInstance>& dyn) {
    World& w = world;
    dyn.clear();
    const Settings& st = w.settings;
    w.env.fillFrame(fp);
    fp.time = w.time;
    fp.camPos = w.camPos;
    fp.view = Mat4::lookAt(w.camPos, w.camPos + w.camFwd, Vec3(0, 1, 0));
    int W = 1280, H = 720;
    if (platform_) platform_->drawableSize(W, H);
    fp.proj = Mat4::perspective(gFov * PI / 180.f, (float)W / std::max(1, H), 0.25f, st.drawDistance + 600.f);
    fp.drawDistance = st.drawDistance;
    fp.lodDistance = st.lodDistance;
    fp.shadows = st.shadows;
    fp.shadowRes = st.shadowRes;
    fp.bloom = st.bloom;
    fp.textures = st.textures;
    fp.ssao = st.ssao;
    fp.ssr = st.ssr;
    fp.motionBlur = st.motionBlur;
    fp.dofFocus = (w.cinematic && screen_ == Screen::Playing) ? length(w.playerPos() - w.camPos) : 0.f;
    fp.renderScale = clampf(st.renderScale * (st.dynamicResolution ? dynScale_ : 1.f), 0.4f, 1.f);
    if (w.env.lightning > 0) fp.ambSky = fp.ambSky + Vec3(0.6f, 0.65f, 0.8f) * w.env.lightning;
    Mat4 vp = fp.proj * fp.view;
    Frustum fr; fr.fromMatrix(vp);
    Vec3 cam = w.camPos;
    float night = fp.night;

    // ---- Vehicles ----
    for (size_t i = 0; i < w.vehicles.size(); i++) {
        const Vehicle& v = w.vehicles[i];
        if (!v.active) continue;
        float d = distXZ(v.pos, cam);
        if (d > st.drawDistance * 0.7f) continue;
        Vec3 ext(v.spec().length, v.spec().height + 3.f, v.spec().length);
        if (!fr.aabbVisible(v.pos - ext, v.pos + ext)) continue;
        bool interior = (int)i == w.player.vehicle && w.player.firstPerson;
        buildVehicleVisual(v, dyn, interior, w.time);
        // Visible drivers.
        bool hasDriver = v.driver != Driver::None && !v.destroyed && v.spec().kind == VehicleKind::Car && d < 90.f;
        if (hasDriver && !((int)i == w.player.vehicle && w.player.firstPerson)) {
            Mat3 R = Mat3::rotY(v.yaw);
            Vec3 seat = v.pos + R * Vec3(v.spec().width * 0.22f, -0.35f, -v.spec().length * 0.08f);
            Rng orng((uint64_t)v.id * 7919u + 1u);
            Outfit o = (int)i == w.player.vehicle ? w.player.outfit : randomOutfit(v.driver == Driver::Police ? PedType::Police : PedType::Resident, orng);
            buildHumanoid(seat, v.yaw, o, 0, 0, 3, dyn);
        }
        if ((int)i == w.player.vehicle && v.spec().kind == VehicleKind::Bike) buildHumanoid(v.pos + Vec3(0, -0.05f, -0.2f), v.yaw, w.player.outfit, 0, 0, 3, dyn);
    }
    // ---- Pedestrians ----
    for (const Ped& p : w.peds) {
        if (!p.active || p.state == PedState::InVehicle) continue;
        float d = distXZ(p.pos, cam);
        if (d > 170.f) continue;
        if (!fr.aabbVisible(p.pos - Vec3(1, 0, 1), p.pos + Vec3(1, 2.2f, 1))) continue;
        int pose = 0;
        if (p.state == PedState::Dead || p.state == PedState::Knocked) pose = 1;
        else if (p.state == PedState::Cower) pose = 4;
        else if (p.type == PedType::Police && p.shootCooldown > 0.6f) pose = 5;
        else if (w.city.isWater(p.pos.x, p.pos.z)) pose = 2;
        float move = (p.state == PedState::Walk || p.state == PedState::Flee || p.state == PedState::Goto) ? (p.state == PedState::Flee ? 1.2f : p.speed / 1.8f) : 0.f;
        buildHumanoid(p.pos, p.yaw, p.look, p.anim, move, pose, dyn, p.umbrella);
    }
    // ---- Player ----
    const Player& pl = w.player;
    if (pl.vehicle < 0 && !(pl.firstPerson && pl.life == LifeState::Alive)) {
        int pose = pl.life == LifeState::Dead ? 1 : pl.swimming ? 2 : pl.freefall ? 6 : pl.aiming || (w.time - pl.lastShotTime < 0.4f) ? 5 : 0;
        buildHumanoid(pl.pos, pl.yaw, pl.outfit, pl.anim, pl.moveAmount, pose, dyn);
    }
    // ---- Photo-scanned props near the camera ----
    {
        float md = st.meshDistance;
        int c0x = (int)std::floor((cam.x - md) / City::CELL), c1x = (int)std::floor((cam.x + md) / City::CELL);
        int c0z = (int)std::floor((cam.z - md) / City::CELL), c1z = (int)std::floor((cam.z + md) / City::CELL);
        for (int cz = std::max(0, c0z); cz <= std::min(City::G - 1, c1z); cz++)
            for (int cx = std::max(0, c0x); cx <= std::min(City::G - 1, c1x); cx++)
                for (const MeshDraw& m : w.city.cellMeshes[cz * City::G + cx]) {
                    Vec3 p = boxCenter(m.xf);
                    if (dist2XZ(p, cam) > md * md) continue;
                    if (!fr.aabbVisible(p - Vec3(3, 1, 3), p + Vec3(3, 8, 3))) continue;
                    fp.meshes.push_back(m);
                }
        fp.meshDistance = md;
    }
    // ---- Wildlife, cash pickups, parachute ----
    buildWildlifeVisuals(w, dyn);
    for (const Pickup& k : w.pickups) {
        if (!k.active || distXZ(k.pos, cam) > 150.f) continue;
        float bob = std::sin(w.time * 3.f + k.pos.x) * 0.1f;
        dyn.push_back(makeBox(k.pos + Vec3(0, 0.35f + bob, 0), Vec3(0.5f, 0.45f, 0.35f), w.time, Vec4(0.25f, 0.42f, 0.2f, matCode(MAT_STD))));
        dyn.push_back(makeBox(k.pos + Vec3(0, 0.62f + bob, 0), Vec3(0.2f, 0.12f, 0.2f), w.time, Vec4(0.25f, 0.42f, 0.2f, matCode(MAT_STD))));
        dyn.push_back(makeBox(k.pos + Vec3(0, 0.05f, 0), Vec3(1.1f, 0.03f, 1.1f), -w.time, Vec4(0.4f, 2.6f, 0.6f, matCode(MAT_EMISSIVE))));
    }
    if (pl.vehicle < 0 && pl.parachute) {
        Vec3 top = pl.pos + Vec3(0, 6.2f, 0);
        Mat3 R = Mat3::rotY(pl.yaw);
        static const Vec3 cols[2] = {Vec3(0.95f, 0.35f, 0.55f), Vec3(0.2f, 0.75f, 0.9f)};
        for (int i = -3; i <= 3; i++) {
            float a = i * 0.22f;
            Vec3 c = top + R * Vec3(std::sin(a) * 4.f, std::cos(a) * 1.2f - 1.2f, 0);
            dyn.push_back(makeBoxR(R * Mat3::rotZ(-a), c, Vec3(1.2f, 0.12f, 2.6f), Vec4(cols[(i + 3) % 2].x, cols[(i + 3) % 2].y, cols[(i + 3) % 2].z, matCode(MAT_STD))));
        }
        for (int sd = -1; sd <= 1; sd += 2) {
            Vec3 a = pl.pos + Vec3(0, 1.6f, 0), b = top + R * Vec3(sd * 3.6f, -1.5f, 0);
            Vec3 mid = (a + b) * 0.5f, dd = b - a;
            dyn.push_back(makeBoxR(Mat3::rotY(std::atan2(dd.x, dd.z)) * Mat3::rotX(-std::asin(clampf(dd.y / length(dd), -1.f, 1.f))), mid, Vec3(0.02f, 0.02f, length(dd)), Vec4(0.9f, 0.9f, 0.9f, matCode(MAT_STD))));
        }
    }
    // ---- Markers ----
    Vec3 tgt; float tr;
    if (w.missions.hasTarget(tgt, tr)) {
        tgt.y = w.city.groundHeight(tgt.x, tgt.z);
        markerBeam(dyn, tgt, Vec3(2.6f, 1.9f, 0.3f), std::min(tr, 8.f), w.time);
    }
    if (w.missions.active < 0 && !w.missions.taxiActive)
        for (int i = 0; i < (int)w.missions.defs.size(); i++)
            if (w.missions.available(i, w) && distXZ(w.missions.defs[i].start, cam) < 500.f)
                markerBeam(dyn, w.missions.defs[i].start, Vec3(2.8f, 1.6f, 0.2f), 1.2f, w.time, 6.f);
    if (w.missions.missionVehicle >= 0 && w.player.vehicle != w.missions.missionVehicle) {
        const Vehicle& mv = w.vehicles[w.missions.missionVehicle];
        dyn.push_back(makeBox(mv.pos + Vec3(0, mv.spec().height + 1.2f + std::sin(w.time * 3.f) * 0.2f, 0), Vec3(0.5f, 0.5f, 0.5f), w.time, Vec4(0.3f, 2.5f, 3.f, matCode(MAT_EMISSIVE))));
    }
    for (const POI& poi : w.city.pois) {
        if (distXZ(poi.pos, cam) > 70.f) continue;
        float a = w.time * 1.5f;
        for (int k = 0; k < 6; k++) {
            float b = a + k * TAU / 6;
            dyn.push_back(makeBox(poi.pos + Vec3(std::sin(b) * 0.9f, 0.08f, std::cos(b) * 0.9f), Vec3(0.25f, 0.06f, 0.25f), b, Vec4(0.3f, 1.8f, 2.4f, matCode(MAT_EMISSIVE))));
        }
    }
    if (w.player.inPenthouse || distXZ(cam, w.city.penthouse.center) < 60.f) {
        markerBeam(dyn, w.city.penthouse.elevatorTop, Vec3(0.3f, 1.8f, 2.4f), 0.8f, w.time, 0.3f);
        markerBeam(dyn, w.city.penthouse.bedPos, Vec3(0.3f, 1.8f, 2.4f), 0.8f, w.time, 0.3f);
    }
    // ---- Traffic signal heads ----
    for (int n : w.city.signalNodes) {
        const RoadNode& node = w.city.nodes[n];
        if (distXZ(node.pos, cam) > 230.f) continue;
        float phase = std::fmod(w.time + (float)((n * 7) % 24), 24.f);
        auto col = [&](bool alongX) {
            float t = alongX ? phase : std::fmod(phase + 12.f, 24.f);
            if (t < 10.f) return Vec3(0.2f, 3.0f, 0.7f);
            if (t < 12.f) return Vec3(3.0f, 2.2f, 0.2f);
            return Vec3(3.2f, 0.2f, 0.15f);
        };
        Vec3 cx = col(true), cz = col(false);
        for (int q = 0; q < 4; q++) {
            float sx = q % 2 ? 1.f : -1.f, sz = q / 2 ? 1.f : -1.f;
            Vec3 cp(node.pos.x + sx * (City::ROAD_HALF + 0.8f), 4.6f, node.pos.z + sz * (City::ROAD_HALF + 0.8f));
            dyn.push_back(makeBox(cp + Vec3(-sx * 0.31f, 0.3f, 0), Vec3(0.05f, 0.3f, 0.3f), 0, Vec4(cx.x, cx.y, cx.z, matCode(MAT_EMISSIVE))));
            dyn.push_back(makeBox(cp + Vec3(0, 0.3f, -sz * 0.31f), Vec3(0.3f, 0.3f, 0.05f), 0, Vec4(cz.x, cz.y, cz.z, matCode(MAT_EMISSIVE))));
        }
    }
    // ---- Lamps (bulbs glow only at night) ----
    std::vector<std::pair<float, PointLight>> cand;
    if (night > 0.25f) {
        for (const Vec3& l : w.city.lamps) {
            float d = distXZ(l, cam);
            if (d > 320.f) continue;
            dyn.push_back(makeBox(l + Vec3(0, 0.12f, 0), Vec3(0.45f, 0.1f, 0.6f), 0, Vec4(3.5f * night, 2.6f * night, 1.6f * night, matCode(MAT_EMISSIVE))));
            if (d < 200.f) cand.push_back({d, {l, 20.f, Vec3(1.0f, 0.72f, 0.42f) * (1.6f * night)}});
        }
        for (const PointLight& n : w.city.neons) {
            float d = distXZ(n.pos, cam);
            if (d < 150.f) cand.push_back({d * 1.1f, {n.pos, n.radius, n.color * (1.5f * night)}});
        }
    }
    for (const Vehicle& v : w.vehicles) {
        if (!v.active || v.destroyed) continue;
        float d = distXZ(v.pos, cam);
        if (d > 160.f) continue;
        if (v.lightsOn && v.spec().kind == VehicleKind::Car) cand.push_back({d * 0.8f, {v.pos + v.forward() * (v.spec().length * 0.5f + 5.f) + Vec3(0, 0.9f, 0), 16.f, Vec3(2.0f, 1.9f, 1.7f)}});
        if (v.sirenOn) {
            bool ph = std::fmod(w.time * 3.f, 1.f) < 0.5f;
            cand.push_back({d * 0.4f, {v.pos + Vec3(0, v.spec().height + 0.8f, 0), 22.f, ph ? Vec3(5.f, 0.3f, 0.3f) : Vec3(0.4f, 0.7f, 5.5f)}});
        }
    }
    if (w.time - pl.lastShotTime < 0.06f) cand.push_back({0, {pl.pos + Vec3(0, 1.5f, 0) + forwardFromYaw(pl.yaw), 10.f, Vec3(5.f, 3.5f, 1.5f)}});
    for (const Particle& pt : w.particles)
        if (pt.emissive && pt.size > 0.5f && pt.life > 0.2f && cand.size() < 400) cand.push_back({distXZ(pt.pos, cam) * 0.6f, {pt.pos, 12.f, pt.color * 0.5f}});
    std::sort(cand.begin(), cand.end(), [](const std::pair<float, PointLight>& a, const std::pair<float, PointLight>& b) { return a.first < b.first; });
    for (size_t i = 0; i < cand.size() && (int)i < st.maxLights; i++) fp.lights.push_back(cand[i].second);

    // ---- Police helicopter searchlight ----
    if (w.wanted.heliVehicle >= 0 && w.vehicles[w.wanted.heliVehicle].active && !w.vehicles[w.wanted.heliVehicle].destroyed) {
        const Vehicle& h = w.vehicles[w.wanted.heliVehicle];
        Vec3 target = w.wanted.stars > 0 ? (w.wanted.seenNow ? w.playerPos() : w.wanted.lastKnown) : h.pos + Vec3(0, -50, 0);
        fp.spotOn = true;
        fp.spotPos = h.pos + Vec3(0, -0.2f, 0) + h.forward() * 2.8f;
        fp.spotDir = normalize(target - fp.spotPos);
        fp.spotColor = Vec3(1.6f, 1.6f, 1.5f) * (0.15f + night * 0.85f);
        fp.spotCos = std::cos(0.07f);
        // Visible beam: a long, thin emissive box from the heli towards the target.
        Vec3 mid = (fp.spotPos + target) * 0.5f;
        float len = length(target - fp.spotPos);
        Vec3 dd = fp.spotDir;
        float yaw = std::atan2(dd.x, dd.z), pitch = -std::asin(clampf(dd.y, -1.f, 1.f));
        if (night > 0.3f) dyn.push_back(makeBoxR(Mat3::rotY(yaw) * Mat3::rotX(pitch), mid, Vec3(0.18f, 0.18f, len), Vec4(0.32f, 0.32f, 0.3f, matCode(MAT_EMISSIVE))));
    }

    // ---- Particles ----
    for (const Particle& pt : w.particles) {
        float k = clampf(pt.life / pt.maxLife, 0.f, 1.f);
        float s = pt.size * (pt.emissive ? k : (1.6f - 0.6f * k));
        Vec3 c = pt.color * (pt.emissive ? k + 0.2f : 1.f);
        dyn.push_back(makeBox(pt.pos, Vec3(s, s, s), pt.pos.x * 3.f, Vec4(c.x, c.y, c.z, matCode(pt.emissive ? MAT_EMISSIVE : MAT_STD))));
    }
    // ---- Rain streaks ----
    int drops = (int)(w.env.rain * (st.profile == QualityProfile::Ultra ? 1400 : st.profile == QualityProfile::High ? 1000 : 500));
    if (w.player.inPenthouse) drops /= 2;
    Vec3 windDir(0.25f * w.env.wind, 0, 0.1f * w.env.wind);
    Mat3 tilt = Mat3::rotZ(-windDir.x * 0.4f) * Mat3::rotX(windDir.z * 0.4f);
    for (int i = 0; i < drops; i++) {
        float hx = hashf((uint32_t)i * 3 + 1), hz = hashf((uint32_t)i * 3 + 2), hy = hashf((uint32_t)i * 3 + 3);
        float y = cam.y + 14.f - std::fmod(w.time * 16.f + hy * 28.f, 28.f);
        Vec3 pos(cam.x + (hx - 0.5f) * 50.f + windDir.x * (cam.y + 14.f - y), y, cam.z + (hz - 0.5f) * 50.f + windDir.z * (cam.y + 14.f - y));
        dyn.push_back(makeBoxR(tilt, pos, Vec3(0.018f, 0.55f, 0.018f), Vec4(0.55f, 0.6f, 0.7f, matCode(MAT_EMISSIVE))));
    }
}

// ---------------------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------
// Menus: main menu, pause, settings, credits.
bool Game::saveExists() const { std::ifstream f(savePath()); return (bool)f; }

void Game::rebuildMenu() {
    auto& it = hudCtx_.items;
    it.clear();
    const Settings& st = world.settings;
    auto onoff = [](bool b) { return std::string(b ? "ON" : "OFF"); };
    auto pct = [](float v) { return std::to_string((int)std::lround(v * 100)) + "%"; };
    switch (screen_) {
        case Screen::Title:
            hudCtx_.menuTitle = "";
            if (saveExists()) it.push_back({"CONTINUE", ""});
            it.push_back({"NEW GAME", ""}); it.push_back({"SETTINGS", ""}); it.push_back({"CONTROLS", ""});
            it.push_back({"CREDITS", ""}); it.push_back({"QUIT", ""});
            break;
        case Screen::Paused:
            hudCtx_.menuTitle = "PAUSED";
            for (const char* l : {"RESUME", "SETTINGS", "SAVE GAME", "LOAD GAME", "CONTROLS", "QUIT TO TITLE", "QUIT TO DESKTOP"}) it.push_back({l, ""});
            break;
        case Screen::Settings: {
            hudCtx_.menuTitle = "SETTINGS";
            char sens[16]; std::snprintf(sens, sizeof(sens), "%.1f", st.mouseSensitivity);
            it.push_back({"QUALITY", profileName(st.profile)});
            it.push_back({"MASTER VOLUME", pct(st.masterVolume)});
            it.push_back({"MUSIC VOLUME", pct(st.musicVolume)});
            it.push_back({"EFFECTS VOLUME", pct(st.sfxVolume)});
            it.push_back({"LOOK SENSITIVITY", sens});
            it.push_back({"INVERT LOOK", onoff(st.invertY)});
            it.push_back({"VIBRATION", onoff(st.vibration)});
            it.push_back({"PHOTO TEXTURES", onoff(st.textures)});
            it.push_back({"AMBIENT OCCLUSION", onoff(st.ssao)});
            it.push_back({"REFLECTIONS", onoff(st.ssr)});
            it.push_back({"MOTION BLUR", onoff(st.motionBlur > 0.f)});
            it.push_back({"FULLSCREEN", onoff(st.fullscreen)});
            it.push_back({"SHOW FPS", onoff(hudCtx_.showStats)});
            it.push_back({"BACK", ""});
        } break;
        case Screen::Credits: hudCtx_.menuTitle = "CREDITS"; it.push_back({"BACK", ""}); break;
        default: hudCtx_.menuTitle.clear(); break;
    }
    if (!it.empty()) hudCtx_.menuIndex = std::min(hudCtx_.menuIndex, (int)it.size() - 1);
}

void Game::adjustSetting(const std::string& l, int dir, const std::string& settingsPath) {
    Settings& st = world.settings;
    auto vol = [&](float& v) { v = clampf(std::round((v + dir * 0.1f) * 10.f) / 10.f, 0.f, 1.f); };
    if (l == "QUALITY") {
        int p = ((int)st.profile + dir + 5) % 5;
        bool wasLegacy = st.legacyRenderer;
        Settings keep = st;
        st.applyProfile((QualityProfile)p);
        st.mouseSensitivity = keep.mouseSensitivity; st.invertY = keep.invertY; st.vibration = keep.vibration;
        st.masterVolume = keep.masterVolume; st.musicVolume = keep.musicVolume; st.sfxVolume = keep.sfxVolume; st.fullscreen = keep.fullscreen;
        if (st.legacyRenderer != wasLegacy) { hudCtx_.saveStatus = "RENDERER CHANGE APPLIES AFTER RESTART"; st.legacyRenderer = wasLegacy; saveStatusTimer_ = 3.f; }
    } else if (l == "MASTER VOLUME") vol(st.masterVolume);
    else if (l == "MUSIC VOLUME") vol(st.musicVolume);
    else if (l == "EFFECTS VOLUME") vol(st.sfxVolume);
    else if (l == "LOOK SENSITIVITY") st.mouseSensitivity = clampf(st.mouseSensitivity + dir * 0.1f, 0.2f, 3.f);
    else if (l == "INVERT LOOK") st.invertY = !st.invertY;
    else if (l == "VIBRATION") { st.vibration = !st.vibration; if (st.vibration && platform_) platform_->rumble(0.5f, 0.5f, 200); }
    else if (l == "PHOTO TEXTURES") st.textures = !st.textures;
    else if (l == "AMBIENT OCCLUSION") st.ssao = !st.ssao;
    else if (l == "REFLECTIONS") st.ssr = !st.ssr;
    else if (l == "MOTION BLUR") st.motionBlur = st.motionBlur > 0.f ? 0.f : 0.6f;
    else if (l == "FULLSCREEN") { st.fullscreen = !st.fullscreen; if (platform_) platform_->setFullscreen(st.fullscreen); }
    else if (l == "SHOW FPS") hudCtx_.showStats = !hudCtx_.showStats;
    else return;
    st.save(settingsPath);
    world.sound(SoundType::Beep, world.camPos, 0.3f);
}

void Game::newGame() {
    World& w = world;
    w.missions.abort(w);
    w.missions.completed.assign(w.missions.defs.size(), false);
    w.missions.taxiActive = false;
    clearWanted(w);
    if (w.player.vehicle >= 0) { w.vehicles[w.player.vehicle].driver = Driver::None; w.player.vehicle = -1; }
    Settings keep = w.settings;
    Outfit outfit = w.player.outfit;
    w.player = Player();
    w.player.outfit = outfit;
    w.settings = keep;
    w.player.pos = w.city.playerStart;
    w.player.yaw = w.player.camYaw = w.city.playerStartYaw;
    w.env.hours = 9.5f; w.env.day = 1;
    w.env.setWeather(Weather::Clear, true);
    for (Vehicle& v : w.vehicles) if (!v.persistent) v.active = false;
    for (Ped& p : w.peds) p.active = false;
    for (Pickup& k : w.pickups) k.active = false;
    std::fill(w.poiCooldown.begin(), w.poiCooldown.end(), 0.f);
    std::fill(spotState_.begin(), spotState_.end(), 0);
    w.feed.clear(); w.notes.clear();
    hudCtx_.introTime = 0;
    screen_ = Screen::Intro;
}

void Game::menuInput(const Controls& cIn, const std::string& settingsPath) {
    rebuildMenu();
    auto& it = hudCtx_.items;
    int n = (int)it.size();
    if (n == 0) return;
    Controls c = cIn;
    if (touch_.tapped) {  // tap a menu entry (positions mirror Hud::drawMenu / the title layout)
        float W = (float)hudCtx_.width, H = (float)hudCtx_.height;
        float s = std::max(1.f, std::floor(H / 300.f));
        float px = touch_.tapX * W, py = touch_.tapY * H;
        for (int i = 0; i < n; i++) {
            bool hit;
            if (screen_ == Screen::Title) { float y = H * 0.45f + i * 24 * s; hit = py > y - 6 * s && py < y + 18 * s && px < W * 0.45f; }
            else { float y = H * 0.18f + 50 * s + i * 20 * s; hit = py > y - 5 * s && py < y + 15 * s && std::fabs(px - W * 0.5f) < 160 * s; }
            if (hit) {
                hudCtx_.menuIndex = i;
                if (screen_ == Screen::Settings && !it[i].second.empty()) { if (px < W * 0.5f) c.menuLeft = true; else c.menuRight = true; }
                else c.menuSelect = true;
            }
        }
        if (screen_ == Screen::Credits) c.back = true;
    }
    if (c.menuUp) { hudCtx_.menuIndex = (hudCtx_.menuIndex + n - 1) % n; world.sound(SoundType::Footstep, world.camPos, 0.4f); }
    if (c.menuDown) { hudCtx_.menuIndex = (hudCtx_.menuIndex + 1) % n; world.sound(SoundType::Footstep, world.camPos, 0.4f); }
    const std::string label = it[hudCtx_.menuIndex].first;
    if (screen_ == Screen::Settings && (c.menuLeft || c.menuRight)) adjustSetting(label, c.menuRight ? 1 : -1, settingsPath);
    bool back = c.back || (screen_ != Screen::Title && c.pause);
    if (back) {
        if (screen_ == Screen::Paused) { screen_ = Screen::Playing; platform_->setMouseCaptured(true); hudCtx_.showControls = false; }
        else if (screen_ == Screen::Settings) { screen_ = settingsReturn_; hudCtx_.menuIndex = 0; }
        else if (screen_ == Screen::Credits) { screen_ = Screen::Title; hudCtx_.menuIndex = 0; }
        else if (screen_ == Screen::Title && hudCtx_.showControls) hudCtx_.showControls = false;
        return;
    }
    if (!c.menuSelect) return;
    world.sound(SoundType::Beep, world.camPos, 0.4f);
    if (label == "CONTINUE") { doLoad(); screen_ = Screen::Playing; platform_->setMouseCaptured(true); }
    else if (label == "NEW GAME") newGame();
    else if (label == "RESUME") { screen_ = Screen::Playing; platform_->setMouseCaptured(true); hudCtx_.showControls = false; }
    else if (label == "SETTINGS") { settingsReturn_ = screen_; screen_ = Screen::Settings; hudCtx_.menuIndex = 0; hudCtx_.showControls = false; }
    else if (label == "CONTROLS") hudCtx_.showControls = !hudCtx_.showControls;
    else if (label == "CREDITS") { screen_ = Screen::Credits; hudCtx_.menuIndex = 0; }
    else if (label == "SAVE GAME") doSave();
    else if (label == "LOAD GAME") doLoad();
    else if (label == "QUIT TO TITLE") { screen_ = Screen::Title; hudCtx_.menuIndex = 0; hudCtx_.showControls = false; }
    else if (label == "QUIT" || label == "QUIT TO DESKTOP") quit_ = true;
    else if (label == "BACK") { screen_ = screen_ == Screen::Settings ? settingsReturn_ : Screen::Title; hudCtx_.menuIndex = 0; }
    else if (screen_ == Screen::Settings) adjustSetting(label, 1, settingsPath);
}

// Vibration for impacts, gunfire, explosions and taking damage (consumes nothing: audio still
// receives the same sound events afterwards).
void Game::controllerFeedback(float prevHealth) {
    if (!platform_ || !world.settings.vibration) return;
    Vec3 pp = world.playerPos();
    float low = 0, high = 0; int ms = 0;
    for (const SoundEvent& e : world.sounds) {
        float d = length(e.pos - pp);
        if (e.type == SoundType::Crash && d < 12.f) { low = std::max(low, 0.4f + e.volume * 0.6f); high = std::max(high, 0.3f); ms = std::max(ms, 220); }
        if (e.type == SoundType::Gunshot && d < 2.5f) { high = std::max(high, 0.55f); low = std::max(low, 0.15f); ms = std::max(ms, 70); }
        if (e.type == SoundType::Explosion && d < 60.f) { float k = 1.f - d / 60.f; low = std::max(low, k); high = std::max(high, k * 0.8f); ms = std::max(ms, 600); }
        if (e.type == SoundType::Thunder) { low = std::max(low, 0.25f); ms = std::max(ms, 400); }
    }
    if (world.player.health < prevHealth - 1.f) { low = std::max(low, 0.5f); high = std::max(high, 0.3f); ms = std::max(ms, 160); }
    if (Vehicle* v = world.playerVehicle()) {  // engine/road texture while driving fast or off-road
        float sp = v->speed();
        if (sp > 8.f && !world.city.onRoad(v->pos.x, v->pos.z) && v->spec().kind == VehicleKind::Car) { low = std::max(low, 0.18f); ms = std::max(ms, 60); }
        if (v->ctl.handbrake && sp > 10.f) { high = std::max(high, 0.2f); ms = std::max(ms, 60); }
    }
    if (ms > 0) platform_->rumble(low, high, ms);
}

bool Game::writePNG(const std::string& path, int w, int h, const std::vector<uint8_t>& rgb) {
    // Uncompressed (stored) deflate PNG writer: no dependencies.
    static uint32_t crcTable[256];
    static bool init = false;
    if (!init) {
        for (uint32_t n = 0; n < 256; n++) { uint32_t c = n; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crcTable[n] = c; }
        init = true;
    }
    auto crc = [&](const uint8_t* buf, size_t len, uint32_t c = 0xFFFFFFFFu) { for (size_t i = 0; i < len; i++) c = crcTable[(c ^ buf[i]) & 0xFF] ^ (c >> 8); return c; };
    std::vector<uint8_t> raw;
    raw.reserve((size_t)(w * 3 + 1) * h);
    for (int y = h - 1; y >= 0; y--) {  // GL rows are bottom-up
        raw.push_back(0);
        raw.insert(raw.end(), rgb.begin() + (size_t)y * w * 3, rgb.begin() + (size_t)(y + 1) * w * 3);
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    size_t pos = 0;
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    while (pos < raw.size()) {
        size_t n = std::min<size_t>(65535, raw.size() - pos);
        bool last = pos + n == raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back(n & 0xFF); z.push_back((n >> 8) & 0xFF);
        z.push_back(~n & 0xFF); z.push_back((~n >> 8) & 0xFF);
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    }
    uint32_t adler = (b << 16) | a;
    for (int i = 3; i >= 0; i--) z.push_back((adler >> (i * 8)) & 0xFF);
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    auto be32 = [&](uint32_t v) { uint8_t q[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v}; f.write((char*)q, 4); };
    auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
        be32((uint32_t)data.size());
        std::vector<uint8_t> td(type, type + 4);
        td.insert(td.end(), data.begin(), data.end());
        f.write((const char*)td.data(), td.size());
        be32(crc(td.data(), td.size()) ^ 0xFFFFFFFFu);
    };
    const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    f.write((const char*)sig, 8);
    std::vector<uint8_t> ihdr = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
                                 (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h, 8, 2, 0, 0, 0};
    chunk("IHDR", ihdr);
    chunk("IDAT", z);
    chunk("IEND", {});
    return (bool)f;
}

void Game::doSave() {
    bool ok = saveGame(world, savePath());
    hudCtx_.saveStatus = ok ? "GAME SAVED" : "SAVE FAILED";
    world.notify(ok ? "GAME SAVED" : "SAVE FAILED: " + savePath());
    saveStatusTimer_ = 3.f;
}

void Game::doLoad() {
    bool ok = loadGame(world, savePath());
    hudCtx_.saveStatus = ok ? "GAME LOADED" : "NO SAVE FOUND";
    world.notify(ok ? "GAME LOADED" : "NO SAVE FOUND");
    saveStatusTimer_ = 3.f;
    if (ok) std::fill(spotState_.begin(), spotState_.end(), 0);
}

void Game::applyScene(const LaunchOptions& opt) {
    World& w = world;
    const std::string& s = opt.scene;
    auto putInVehicle = [&](VehicleClass cls, const Vec3& pos, float yaw) {
        int id = w.spawnVehicle(cls, pos, yaw, Driver::Player);
        if (id >= 0) { w.player.vehicle = id; w.vehicles[id].parked = false; w.player.camYaw = yaw; }
        return id;
    };
    const POI* diner = w.city.findPOI(POIType::Diner);
    if (s == "drive" || s == "chase") {
        int n = w.city.nearestNode(diner->pos);
        int to = -1;
        for (int nb : w.city.nodes[n].nb) if (nb >= 0 && std::fabs(w.city.nodes[nb].pos.x - w.city.nodes[n].pos.x) < 1.f) to = nb;
        if (to < 0) for (int nb : w.city.nodes[n].nb) if (nb >= 0) to = nb;
        int id = putInVehicle(s == "chase" ? VehicleClass::Muscle : VehicleClass::Sports, w.city.nodes[n].pos, 0);
        if (id >= 0) {
            Vehicle& v = w.vehicles[id];
            v.lane = 2.5f;
            placeOnSegment(w, v, n, to, 14.f);
            v.color = s == "chase" ? Vec3(0.75f, 0.1f, 0.12f) : Vec3(0.95f, 0.45f, 0.65f);
            w.player.camYaw = v.yaw;
        }
        gAutoDrive = true;
        if (s == "chase") addHeatDirect(w, 7.f);
    } else if (s == "downtown") {
        Vec3 p(1450, City::LAND_Y, 1250);
        int n = w.city.nearestNode(p);
        w.player.pos = w.city.nodes[n].pos + Vec3(12, City::LAND_Y, 12);
        w.player.camYaw = 0.6f; w.player.camPitch = 0.25f;
    } else if (s == "penthouse") {
        w.player.ownsPenthouse = true; w.player.inPenthouse = true;
        w.player.pos = w.city.penthouse.center + Vec3(-4, 0.2f, 8);
        w.player.camYaw = 0.6f; w.player.camPitch = -0.05f; w.player.firstPerson = true;
    } else if (s == "beach") {
        w.player.pos = Vec3(w.city.coastX(1200) - 40.f, City::LAND_Y, 1200);
        w.player.camYaw = PI * 0.5f; w.player.camPitch = -0.08f;
    } else if (s == "heli") {
        putInVehicle(VehicleClass::Helicopter, Vec3(1700, 90, 1500), PI * 0.75f);
        w.vehicles[w.player.vehicle].rotor = 1.f;
        w.player.camPitch = -0.35f;
    } else if (s == "skydive") {
        w.player.pos = Vec3(1500, 140, 1150); w.player.parachute = true; w.player.onGround = false;
        w.player.yaw = w.player.camYaw = 2.2f; w.player.camPitch = -0.35f;
    } else if (s == "freefall") {
        w.player.pos = Vec3(1500, 260, 1150); w.player.freefall = true; w.player.onGround = false;
        w.player.vel = Vec3(0, -40, 0); w.player.yaw = w.player.camYaw = 2.2f; w.player.camPitch = -0.6f;
    } else if (s == "convertible" || s == "cinematic") {
        int n = w.city.nearestNode(diner->pos);
        int to = -1;
        for (int nb : w.city.nodes[n].nb) if (nb >= 0 && std::fabs(w.city.nodes[nb].pos.x - w.city.nodes[n].pos.x) < 1.f) to = nb;
        if (to < 0) for (int nb : w.city.nodes[n].nb) if (nb >= 0) to = nb;
        int id = putInVehicle(VehicleClass::Convertible, w.city.nodes[n].pos, 0);
        if (id >= 0) { Vehicle& v = w.vehicles[id]; v.lane = 2.5f; placeOnSegment(w, v, n, to, 14.f); v.color = Vec3(0.1f, 0.65f, 0.6f); w.player.camYaw = v.yaw; }
        gAutoDrive = true;
        w.cinematic = s == "cinematic";
    } else if (s == "heist") {
        int n = w.city.nearestNode(Vec3(1450, 0, 1250));
        int id = w.spawnVehicle(VehicleClass::Armored, w.city.nodes[n].pos + Vec3(-2.5f, City::ROAD_Y, 25), PI, Driver::Traffic);
        if (id >= 0) { w.vehicles[id].health = 300.f; w.player.pos = w.city.nodes[n].pos + Vec3(-5.f, City::LAND_Y, 40); w.player.yaw = w.player.camYaw = PI; w.player.camPitch = -0.2f; }
    } else if (s == "swamp") {
        const WaterRect* best = nullptr; float bd = 1e9f;
        for (const WaterRect& p : w.city.ponds) { float d = distXZ(Vec3((p.x0 + p.x1) * 0.5f, 0, (p.z0 + p.z1) * 0.5f), Vec3(400, 0, 1400)); if (d < bd) { bd = d; best = &p; } }
        if (best) {
            Vec3 c((best->x0 + best->x1) * 0.5f, 0, (best->z0 + best->z1) * 0.5f);
            w.player.pos = Vec3(best->x0 - 6.f, City::LAND_Y, c.z); w.player.yaw = w.player.camYaw = PI * 0.5f; w.player.camPitch = -0.15f;
            for (int i = 0; i < 3; i++) {
                w.animals.emplace_back();
                Animal& g = w.animals.back();
                g.active = true; g.type = AnimalType::Alligator; g.home = c; g.radius = 8.f;
                g.pos = c + Vec3(-6.f + i * 3.f, 0, -3.f + i * 3.f); g.yaw = -PI * 0.5f + i * 0.5f;
            }
        }
    } else if (s == "menu") {
        screen_ = Screen::Title;
    } else if (s == "intro") {
        newGame();
        hudCtx_.introTime = 4.2f;
    } else if (s == "results") {
        auto& r = w.missions.result;
        r.title = "ARMORED HOURS"; r.time = 312.f; r.damage = 18.f; r.maxStars = 2; r.reward = 4000; r.medal = 3; r.timer = 30.f;
        w.post("@solmar_live", "Word on the street: ARMORED HOURS went down. Who is this crew?");
    } else if (s == "port") {
        w.player.pos = Vec3(1900, City::LAND_Y, 2520);
        w.player.camYaw = PI * 0.5f;
    }
    if (opt.hours >= 0) w.env.hours = opt.hours;
    if (opt.weather >= 0) w.env.setWeather((Weather)opt.weather, true);
    w.env.lockWeather = opt.weather >= 0;
}

// ---------------------------------------------------------------------------------------------
int Game::selfTest(int seconds) {
    World& w = world;
    w.headless = true;
    w.settings.applyProfile(QualityProfile::Medium);
    std::printf("[selftest] generating world...\n");
    initWorld(1337, 1);
    screen_ = Screen::Playing;
    int failures = 0;
    auto check = [&](bool ok, const char* what) { std::printf("[selftest] %-58s %s\n", what, ok ? "OK" : "FAIL"); if (!ok) failures++; };
    check(w.city.instances.size() > 10000, "world has > 10k static instances");
    check(w.city.pois.size() >= 10, "points of interest placed");
    check(w.missions.defs.size() >= 5, "story missions built");
    Controls idle;
    int steps = 0;
    auto run = [&](float secs, const Controls& c) {
        int n = (int)(secs / kFixedDt);
        for (int i = 0; i < n; i++) { Controls cc = c; if (i > 0) { cc.enterExit = cc.interact = cc.jump = false; } updateCamera(kFixedDt, cc); updateSimulation(kFixedDt, cc); steps++; }
    };
    run(5.f, idle);
    int cars = 0, peds = 0;
    for (auto& v : w.vehicles) cars += v.active;
    for (auto& p : w.peds) peds += p.active;
    std::printf("[selftest] after 5s: %d vehicles, %d pedestrians\n", cars, peds);
    check(cars > 5, "traffic spawned around the player");
    check(peds > 5, "pedestrians spawned around the player");

    // Mission 0: start, skip dialogue, enter the car, drive (teleport) to the garage.
    Controls e; e.interact = true;
    w.player.pos = w.missions.defs[0].start;
    run(0.2f, e);
    check(w.missions.active == 0, "mission HOMECOMING starts at the diner");
    for (int i = 0; i < 6 && w.missions.active == 0 && w.missions.defs[0].objs[w.missions.step].type == ObjType::Talk; i++) run(0.1f, e), run(0.1f, idle);
    check(w.missions.missionVehicle >= 0, "mission vehicle spawned");
    if (w.missions.missionVehicle >= 0) {
        Vehicle& mv = w.vehicles[w.missions.missionVehicle];
        w.player.pos = mv.pos - mv.right() * 2.0f;
        Controls f; f.enterExit = true;
        run(0.1f, f);
        check(w.player.vehicle == w.missions.missionVehicle, "player entered the mission vehicle");
        int money0 = w.player.money;
        const Objective& drive = w.missions.defs[0].objs[2];
        mv.pos = drive.pos; mv.vel = Vec3();
        run(0.5f, idle);
        for (int i = 0; i < 10 && w.missions.active == 0; i++) run(0.1f, e), run(0.1f, idle);
        run(1.f, idle);
        check(w.missions.completed[0], "mission HOMECOMING passed");
        check(w.player.money > money0, "mission reward paid");
    }
    // Drive with the AI controller for 30 seconds: physics must stay finite.
    gAutoDrive = true;
    run(30.f, idle);
    gAutoDrive = false;
    bool finite = true;
    for (auto& v : w.vehicles) if (v.active && !(std::isfinite(v.pos.x) && std::isfinite(v.pos.y) && std::isfinite(v.pos.z))) finite = false;
    for (auto& p : w.peds) if (p.active && !(std::isfinite(p.pos.x) && std::isfinite(p.pos.z))) finite = false;
    check(finite, "all actor positions finite after 30s of driving");
    if (w.player.vehicle >= 0) std::printf("[selftest] auto-drive moved player to (%.0f, %.0f)\n", w.playerPos().x, w.playerPos().z);

    // Crime: exit the car on a busy street, shoot into the air near witnesses.
    if (w.player.vehicle >= 0) { Controls f; f.enterExit = true; run(0.1f, f); }
    w.player.pos = w.city.playerStart;
    run(6.f, idle);
    w.camFwd = Vec3(0, 1, 0);
    Controls fire; fire.fire = true;
    run(1.0f, fire);
    run(8.f, idle);
    std::printf("[selftest] wanted stars after gunfire: %d (heat %.1f)\n", w.wanted.stars, w.wanted.heat);
    check(w.wanted.stars >= 1, "witnesses reported gunfire (wanted level)");
    run(10.f, idle);
    int police = 0;
    for (auto& v : w.vehicles) police += v.active && v.driver == Driver::Police;
    std::printf("[selftest] police units responding: %d\n", police);
    check(police >= 1, "police dispatched");
    // Evade: teleport far away out of sight and wait.
    w.player.pos = Vec3(300, City::LAND_Y, 2500);
    run(45.f, idle);
    check(w.wanted.stars == 0, "wanted level cleared after evading");

    // Skydive: drop from 200 m, open the parachute, land alive.
    w.player.pos = Vec3(1450, 200, 1250); w.player.vel = Vec3(); w.player.health = 100; w.player.onGround = false;
    run(3.f, idle);
    check(w.player.freefall, "freefall detected after leaving a great height");
    Controls jump; jump.jump = true;
    run(0.05f, jump);
    check(w.player.parachute, "parachute opens");
    run(60.f, idle);
    check(!w.player.parachute && w.player.health > 90.f && w.player.life == LifeState::Alive, "parachute landing is survivable");
    // Armored truck heist: damage it, cash bags drop, collect one.
    clearWanted(w);
    {
        int n = w.city.nearestNode(w.player.pos);
        int id = w.spawnVehicle(VehicleClass::Armored, w.city.nodes[n].pos + Vec3(2.5f, 0, 30), 0, Driver::Traffic);
        check(id >= 0, "armored truck spawns");
        if (id >= 0) {
            w.vehicles[id].health = 400.f;
            run(0.1f, idle);
            int bags = 0; Vec3 bag;
            for (const Pickup& k : w.pickups) if (k.active) { bags++; bag = k.pos; }
            check(w.vehicles[id].looted && bags >= 3, "damaged armored truck spills cash bags");
            int m0 = w.player.money;
            w.player.pos = bag; w.player.vel = Vec3();
            run(0.2f, idle);
            check(w.player.money > m0, "cash bag collected");
            w.vehicles[id].active = false;
        }
    }
    clearWanted(w);

    // ---- Act 2 missions run end to end ----
    auto findMission = [&](const char* id) { for (int i = 0; i < (int)w.missions.defs.size(); i++) if (w.missions.defs[i].id == id) return i; return -1; };
    auto startM = [&](int mi) {
        for (int i = 0; i < mi; i++) w.missions.completed[i] = true;
        w.missions.completed[mi] = false;
        clearWanted(w);
        if (w.player.vehicle >= 0) { Controls f; f.enterExit = true; run(0.1f, f); }
        w.player.inPenthouse = false; w.player.life = LifeState::Alive; w.player.health = 100;
        w.env.hours = 12.f;
        w.player.pos = w.missions.defs[mi].start; w.player.vel = Vec3();
        run(0.1f, e);
        for (int i = 0; i < 12 && w.missions.active == mi && w.missions.defs[mi].objs[w.missions.step].type == ObjType::Talk; i++) run(0.1f, e), run(0.1f, idle);
        if (w.missions.active != mi) std::printf("[selftest] could not start %s (active=%d, vehicle=%d, dist=%.1f, available=%d)\n", w.missions.defs[mi].id.c_str(), w.missions.active, w.player.vehicle, distXZ(w.player.pos, w.missions.defs[mi].start), (int)w.missions.available(mi, w));
        return w.missions.active == mi;
    };
    check((int)w.missions.defs.size() >= 10, "ten story missions defined");
    int mArm = findMission("armored");
    if (mArm >= 0 && startM(mArm)) {
        int tv = w.missions.targetVehicle;
        check(tv >= 0, "ARMORED HOURS: cash truck spawned");
        if (tv >= 0) {
            run(2.f, idle);
            w.vehicles[tv].health = 400.f;
            run(0.2f, idle);
            for (int k = 0; k < 6; k++) for (const Pickup& pk : w.pickups) if (pk.active) { w.player.pos = pk.pos; w.player.vel = Vec3(); run(0.2f, idle); break; }
            clearWanted(w); run(0.5f, idle);
            const Objective& last = w.missions.defs[mArm].objs.back();
            w.player.pos = last.pos; run(0.5f, idle);
        }
        check(w.missions.completed[mArm], "ARMORED HOURS completed (heist, collect, lose cops, lay low)");
    }
    int mTail = findMission("tailgate");
    if (mTail >= 0 && startM(mTail)) {
        int car = w.spawnVehicle(VehicleClass::Sedan, w.player.pos + Vec3(-3, 0, 0), 0, Driver::None);
        w.player.pos = w.vehicles[car].pos - w.vehicles[car].right() * 2.f;
        { Controls f; f.enterExit = true; run(0.1f, f); }
        const Objective& g = w.missions.defs[mTail].objs[2];
        w.vehicles[car].pos = g.pos; w.vehicles[car].vel = Vec3(); run(0.3f, idle);
        int tv = w.missions.targetVehicle;
        check(tv >= 0, "TAILGATE: courier van spawned and drives");
        if (tv >= 0) {
            Vec3 p0 = w.vehicles[tv].pos;
            for (int i = 0; i < 20; i++) { w.vehicles[car].pos = w.vehicles[tv].pos - w.vehicles[tv].forward() * 30.f; w.vehicles[car].vel = Vec3(); run(0.5f, idle); }
            check(distXZ(p0, w.vehicles[tv].pos) > 30.f, "TAILGATE: courier moves along the roads");
            w.vehicles[tv].pos = w.missions.defs[mTail].objs[3].pos; run(0.2f, idle);
            for (int i = 0; i < 12 && w.missions.active == mTail; i++) run(0.1f, e), run(0.1f, idle);
        }
        check(w.missions.completed[mTail], "TAILGATE completed");
    }
    int mLeap = findMission("leap");
    if (mLeap >= 0 && startM(mLeap)) {
        int h = w.missions.missionVehicle;
        if (h >= 0) { w.player.pos = w.vehicles[h].pos + Vec3(2, 0, 0); Controls f; f.enterExit = true; run(0.1f, f); }
        check(w.player.vehicle == h && h >= 0, "LEAP OF FAITH: boarded helicopter");
        if (h >= 0) {
            const Objective& sky = w.missions.defs[mLeap].objs.back();
            w.vehicles[h].pos = sky.pos + Vec3(0, 220, 0); w.vehicles[h].vel = Vec3(); run(0.3f, idle);
            Controls f; f.enterExit = true; run(0.1f, f);
            run(2.f, idle);
            Controls j; j.jump = true; run(0.05f, j);
            run(70.f, idle);
        }
        check(w.missions.completed[mLeap], "LEAP OF FAITH completed (altitude, bail out, land in zone)");
    }
    if (w.missions.active >= 0) w.missions.abort(w);
    clearWanted(w);

    // Save / load round trip.
    std::string path = "selftest_save.sav";
    w.player.money = 4242;
    w.env.hours = 21.25f;
    bool saved = saveGame(w, path);
    w.player.money = 1;
    bool loaded = loadGame(w, path);
    check(saved && loaded && w.player.money == 4242 && std::fabs(w.env.hours - 21.25f) < 0.01f, "save/load round trip");
    std::remove(path.c_str());

    // Time of day and weather progress.
    float h0 = w.env.hours;
    run(5.f, idle);
    check(w.env.hours != h0, "day/night cycle advances");
    run(std::max(0, seconds - 120) * 1.f, idle);
    std::printf("[selftest] simulated %d steps (%.0f s). %s\n", steps, steps * kFixedDt, failures ? "FAILURES" : "ALL PASSED");
    return failures ? 1 : 0;
}

// ---------------------------------------------------------------------------------------------
bool Game::initPlatform(const LaunchOptions& opt) {
    platform_.reset(createPlatform());
    WindowConfig cfg;
    cfg.width = opt.width > 0 ? opt.width : world.settings.width;
    cfg.height = opt.height > 0 ? opt.height : world.settings.height;
    cfg.fullscreen = opt.fullscreen || world.settings.fullscreen;
    cfg.vsync = opt.screenshot.empty() && world.settings.vsync;
    cfg.api = world.settings.legacyRenderer ? GraphicsApi::OpenGLLegacy11 : GraphicsApi::OpenGL33Core;
#if defined(__ANDROID__)
    cfg.api = GraphicsApi::GLES3;
    cfg.fullscreen = true;
#endif
    if (opt.gles) cfg.api = GraphicsApi::GLES3;
    if (!platform_->init(cfg)) return false;
    userPath_ = platform_->userDataPath();
    if (platform_->actualApi() == GraphicsApi::OpenGL33Core || platform_->actualApi() == GraphicsApi::GLES3) renderer_.reset(createRendererGL33());
    else { renderer_.reset(createRendererLegacyGL()); world.settings.legacyRenderer = true; }
    if (!renderer_->init(platform_.get())) {
        std::fprintf(stderr, "Renderer init failed. Try --legacy.\n");
        return false;
    }
    return true;
}

int Game::run(const LaunchOptions& opt) {
    if (opt.selftestSeconds > 0) return selfTest(opt.selftestSeconds);
    // Settings: profile defaults, command-line overrides, then the user's settings.ini.
    world.settings.applyProfile(QualityProfile::High);
    if (opt.legacy) world.settings.applyProfile(QualityProfile::Legacy);
    if (opt.profile >= 0) world.settings.applyProfile((QualityProfile)opt.profile);
#if defined(__ANDROID__)
    // Phones: battery- and thermal-friendly defaults (changeable in Settings).
    world.settings.applyProfile(QualityProfile::Low);
    world.settings.textures = true;
    world.settings.meshDistance = 70.f;
    world.settings.renderScale = 0.8f;
#endif
    if (!initPlatform(opt)) return 1;
    if (opt.noTextures) world.settings.textures = false;
    std::string settingsPath = userPath_ + "settings.ini";
    if (opt.profile < 0 && !opt.legacy && opt.screenshot.empty()) {
        Settings s = world.settings;
        if (s.load(settingsPath) && s.legacyRenderer == world.settings.legacyRenderer) world.settings = s;
    }
    std::printf("[game] profile %s, renderer %s, user data %s\n", profileName(world.settings.profile), renderer_->name(), userPath_.c_str());
    double t0 = platform_->timeSeconds();
    initWorld(opt.seed, world.settings.worldDetail);
    renderer_->uploadStatic(world.city.instances, world.city.chunks);
    std::printf("[game] world ready in %.2f s\n", platform_->timeSeconds() - t0);
    if (!opt.noAudio) audio_.init(platform_.get());
    bool shot = !opt.screenshot.empty();
    touch_.enabled = opt.touch;
#if defined(__ANDROID__)
    touch_.enabled = true;
#endif
    hudCtx_.touch = &touch_;
    if (shot || opt.skipTitle) screen_ = Screen::Playing;
    if (shot) applyScene(opt);
    else if (opt.hours >= 0 || opt.weather >= 0) applyScene(opt);
    if (screen_ == Screen::Playing && !shot) platform_->setMouseCaptured(true);

    double last = platform_->timeSeconds();
    float acc = 0;
    int frame = 0;
    float fpsTimer = 0; int fpsFrames = 0;
    while (!quit_) {
        double now = platform_->timeSeconds();
        float frameDt = (float)std::min(0.1, now - last);
        last = now;
        frameAvg_ = lerpf(frameAvg_, frameDt * 1000.f, 0.05f);
        fpsTimer += frameDt; fpsFrames++;
        if (fpsTimer > 0.5f) { hudCtx_.fps = fpsFrames / fpsTimer; fpsTimer = 0; fpsFrames = 0; }
        if (shot) frameDt = 1.f / 30.f;
        platform_->pollEvents(input_);
        if (input_.quitRequested) break;
        {
            int tw = 1280, th = 720;
            platform_->drawableSize(tw, th);
            Vehicle* tv = world.playerVehicle();
            touch_.releaseAll(input_);
            touch_.apply(input_, screen_ == Screen::Playing, tv != nullptr, tv && tv->spec().kind == VehicleKind::Heli, (float)tw / std::max(1, th), (float)tw, (float)th);
        }
        Controls c = shot ? Controls() : readControls(input_);
        if (c.stats) hudCtx_.showStats = !hudCtx_.showStats;
        if (input_.focusLost && screen_ == Screen::Playing) { screen_ = Screen::Paused; platform_->setMouseCaptured(false); }

        switch (screen_) {
            case Screen::Title: case Screen::Paused: case Screen::Settings: case Screen::Credits:
                if (screen_ == Screen::Title) { hudCtx_.titleTime += frameDt; updateSimulation(frameDt, Controls()); }
                menuInput(c, settingsPath);
                break;
            case Screen::Intro: {
                hudCtx_.introTime += frameDt;
                updateSimulation(frameDt, Controls());
                if (hudCtx_.introTime > 14.f || c.menuSelect || c.back || c.pause || input_.padWasPressed(PadButton::Start) || touch_.tapped) {
                    screen_ = Screen::Playing;
                    platform_->setMouseCaptured(true);
                    world.say("MARISOL IS WAITING AT THE SUNRISE DINER - FOLLOW THE YELLOW MARKER.", 6.f);
                }
            } break;
            case Screen::Playing: {
                if (c.pause) { screen_ = Screen::Paused; hudCtx_.menuIndex = 0; hudCtx_.showControls = false; platform_->setMouseCaptured(false); break; }
                if (c.map) { screen_ = Screen::Map; break; }
                if (c.quickSave) doSave();
                if (c.quickLoad) doLoad();
                acc += frameDt;
                int steps = 0;
                Controls cc = c;
                while (acc >= kFixedDt && steps < 5) {
                    updateSimulation(kFixedDt, cc);
                    cc.enterExit = cc.interact = cc.jump = cc.camToggle = cc.radio = cc.taxi = false;
                    acc -= kFixedDt;
                    steps++;
                }
                if (steps == 5) acc = 0;
                if (world.missions.justPassed) {
                    world.missions.justPassed = false;
                    if (saveGame(world, savePath())) world.notify("AUTOSAVED", 2.f);
                }
            } break;
            case Screen::Map:
                if (c.map || c.pause || c.back || touch_.tapped) screen_ = Screen::Playing;
                break;
        }
        saveStatusTimer_ -= frameDt;
        if (saveStatusTimer_ <= 0) hudCtx_.saveStatus.clear();
        updateCamera(frameDt, screen_ == Screen::Playing ? c : Controls());
        controllerFeedback(rumbleHealth_);
        rumbleHealth_ = world.player.health;
        hudCtx_.gamepad = input_.usingGamepad;
        rebuildMenu();
        audio_.update(world, frameDt);

        int W, H;
        platform_->drawableSize(W, H);
        if (world.settings.dynamicResolution && !shot) {
            if (frameAvg_ > world.settings.targetFrameMs * 1.15f) dynScale_ = std::max(0.55f, dynScale_ - 0.01f);
            else if (frameAvg_ < world.settings.targetFrameMs * 0.85f) dynScale_ = std::min(1.f, dynScale_ + 0.005f);
        }
        FrameParams fp;
        buildFrame(fp, dyn_);
        renderer_->renderScene(W, H, fp, dyn_);
        ui_.clear();
        hudCtx_.screen = screen_;
        hudCtx_.width = W; hudCtx_.height = H;
        hudCtx_.viewProj = fp.proj * fp.view;
        hudCtx_.stats = renderer_->stats;
        hudCtx_.rendererName = renderer_->name();
        hudCtx_.frameMs = frameAvg_;
        hudCtx_.renderScale = fp.renderScale;
        if (!(shot && opt.scene == "clean")) hud_.draw(world, ui_, hudCtx_);
        renderer_->render2D(W, H, ui_.tris);
        frame++;
        if (shot && frame >= opt.frames) {
            std::vector<uint8_t> rgb;
            renderer_->readPixels(W, H, rgb);
            bool ok = writePNG(opt.screenshot, W, H, rgb);
            std::printf("[game] screenshot %s (%dx%d) %s; %d draw calls, %d instances\n", opt.screenshot.c_str(), W, H, ok ? "written" : "FAILED",
                        renderer_->stats.drawCalls, renderer_->stats.instances);
            break;
        }
        platform_->swapBuffers();
    }
    world.settings.save(settingsPath);
    audio_.shutdown();
    renderer_->shutdown();
    platform_->shutdown();
    return 0;
}

}  // namespace tw
