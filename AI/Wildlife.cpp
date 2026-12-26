// Wildlife: flocks of seagulls (coast) and pigeons (city) that circle, land and scatter at gunfire,
// and alligators in the Sawgrass Marsh ponds that lunge at people who get too close.
#include "AI.h"
#include <algorithm>

namespace tw {

static int countActive(const World& w, AnimalType t) {
    int n = 0;
    for (const Animal& a : w.animals) n += a.active && a.type == t;
    return n;
}

static Animal* freeSlot(World& w) {
    for (Animal& a : w.animals) if (!a.active) return &a;
    if (w.animals.size() < 160) { w.animals.emplace_back(); return &w.animals.back(); }
    return nullptr;
}

void updateWildlife(World& w, float dt) {
    Vec3 pp = w.playerPos();
    bool gunfire = w.time - w.player.lastShotTime < 0.1f;
    // Spawn a flock when few birds are around.
    int birds = countActive(w, AnimalType::Seagull) + countActive(w, AnimalType::Pigeon);
    if (birds < 24 && w.rng.chance(dt * 0.5f)) {
        float a = w.rng.range(0, TAU), r = w.rng.range(40.f, 120.f);
        Vec3 c = pp + Vec3(std::sin(a) * r, 0, std::cos(a) * r);
        District d = w.city.districtAt(c.x, c.z);
        bool coast = d == District::Beach || d == District::Ocean || d == District::OceanStrip || d == District::Port || d == District::Island;
        AnimalType t = coast ? AnimalType::Seagull : AnimalType::Pigeon;
        if (d != District::Swamp && d != District::Forest) {
            int n = w.rng.irange(6, 12);
            float h = coast ? w.rng.range(14.f, 35.f) : w.rng.range(18.f, 45.f);
            for (int i = 0; i < n; i++) {
                Animal* b = freeSlot(w);
                if (!b) break;
                *b = Animal();
                b->active = true; b->type = t; b->home = c;
                b->radius = w.rng.range(10.f, 26.f); b->height = h + w.rng.range(-3.f, 3.f);
                b->phase = w.rng.range(0, TAU); b->anim = w.rng.range(0, TAU);
                b->timer = w.rng.range(0.6f, 1.4f);  // angular speed factor
                b->pos = c + Vec3(std::sin(b->phase) * b->radius, b->height, std::cos(b->phase) * b->radius);
            }
        }
    }
    // Alligators live in swamp ponds near the player.
    if (countActive(w, AnimalType::Alligator) < 5 && w.rng.chance(dt * 0.4f)) {
        for (const WaterRect& p : w.city.ponds) {
            Vec3 c((p.x0 + p.x1) * 0.5f, 0, (p.z0 + p.z1) * 0.5f);
            float d = distXZ(c, pp);
            if (d < 50.f || d > 160.f) continue;
            Animal* g = freeSlot(w);
            if (!g) break;
            *g = Animal();
            g->active = true; g->type = AnimalType::Alligator; g->home = c;
            g->pos = c + Vec3(w.rng.range(-5.f, 5.f), 0, w.rng.range(-5.f, 5.f));
            g->yaw = w.rng.range(0, TAU);
            g->radius = std::max(6.f, std::min(p.x1 - p.x0, p.z1 - p.z0) * 0.5f + 4.f);
            break;
        }
    }
    for (Animal& a : w.animals) {
        if (!a.active) continue;
        float dp = distXZ(a.pos, pp);
        if (dp > 260.f) { a.active = false; continue; }
        if (a.type != AnimalType::Alligator) {
            if (gunfire && dp < 80.f) a.fleeing = true;
            a.anim += dt * (a.fleeing ? 22.f : 12.f);
            if (a.fleeing) {
                Vec3 away = normalize(a.pos - pp + Vec3(0.01f, 0, 0));
                a.vel = lerp(a.vel, away * 18.f + Vec3(0, 6.f, 0), 1.f - std::exp(-dt * 2.f));
                a.pos += a.vel * dt;
                if (a.pos.y > 120.f) a.active = false;
            } else {
                a.phase += dt * a.timer * 9.f / a.radius;
                Vec3 target = a.home + Vec3(std::sin(a.phase) * a.radius, a.height + std::sin(a.phase * 2.3f) * 2.f, std::cos(a.phase) * a.radius);
                a.vel = (target - a.pos) * 2.f;
                a.pos += a.vel * dt;
            }
            if (length2(a.vel) > 0.01f) a.yaw = yawFromDir(a.vel);
            continue;
        }
        // Alligator: lazy patrol of its pond, lunges at a nearby player on foot.
        a.biteCooldown = std::max(0.f, a.biteCooldown - dt);
        bool playerNear = w.player.vehicle < 0 && w.player.life == LifeState::Alive && dp < 9.f;
        Vec3 goal;
        float speed;
        if (a.health <= 0) { a.anim = 0; continue; }
        if (playerNear) { goal = pp; speed = dp < 4.f ? 5.5f : 3.f; }
        else {
            a.timer -= dt;
            if (a.timer <= 0) { a.phase = w.rng.range(0, TAU); a.timer = w.rng.range(4.f, 9.f); }
            goal = a.home + Vec3(std::sin(a.phase), 0, std::cos(a.phase)) * (a.radius * 0.6f);
            speed = 0.8f;
        }
        Vec3 to = goal - a.pos; to.y = 0;
        float d = length(to);
        if (d > 0.5f) {
            float ty = yawFromDir(to);
            a.yaw += clampf(wrapAngle(ty - a.yaw), -2.f * dt, 2.f * dt);
            a.pos += forwardFromYaw(a.yaw) * speed * dt;
            a.anim += dt * speed * 3.f;
        }
        if (distXZ(a.pos, a.home) > a.radius + 6.f) a.pos = a.home + normalize(a.pos - a.home) * (a.radius + 6.f);
        float lvl;
        a.pos.y = w.city.isWater(a.pos.x, a.pos.z, &lvl) ? lvl - 0.25f : w.city.groundHeight(a.pos.x, a.pos.z);
        if (playerNear && dp < 1.8f && a.biteCooldown <= 0) {
            w.player.health -= 14.f;
            a.biteCooldown = 1.6f;
            w.sound(SoundType::Crash, a.pos, 0.5f);
            w.notify("ALLIGATOR! GET AWAY FROM THE WATER", 2.f);
        }
    }
}

void buildWildlifeVisuals(const World& w, std::vector<BoxInstance>& out) {
    for (const Animal& a : w.animals) {
        if (!a.active || distXZ(a.pos, w.camPos) > 220.f) continue;
        Mat3 R = Mat3::rotY(a.yaw);
        if (a.type == AnimalType::Alligator) {
            Vec4 skin(0.2f, 0.26f, 0.14f, matCode(MAT_STD)), belly(0.55f, 0.55f, 0.4f, matCode(MAT_STD));
            float sw = std::sin(a.anim) * 0.25f;
            out.push_back(makeBoxR(R, a.pos + R * Vec3(0, 0.25f, 0), Vec3(0.75f, 0.35f, 1.8f), skin));
            out.push_back(makeBoxR(R, a.pos + R * Vec3(0, 0.12f, 0), Vec3(0.7f, 0.12f, 1.7f), belly));
            Mat3 H = R * Mat3::rotX(a.biteCooldown > 1.2f ? -0.3f : 0.f);
            out.push_back(makeBoxR(H, a.pos + R * Vec3(0, 0.28f, 1.25f), Vec3(0.45f, 0.25f, 0.8f), skin));
            for (int s = -1; s <= 1; s += 2) out.push_back(makeBoxR(R, a.pos + R * Vec3(s * 0.12f, 0.42f, 1.05f), Vec3(0.08f, 0.08f, 0.08f), Vec4(1.4f, 1.2f, 0.2f, matCode(MAT_EMISSIVE))));
            Mat3 T1 = R * Mat3::rotY(sw);
            out.push_back(makeBoxR(T1, a.pos + R * Vec3(0, 0.22f, -0.9f) + T1 * Vec3(0, 0, -0.6f), Vec3(0.45f, 0.25f, 1.2f), skin));
            Mat3 T2 = T1 * Mat3::rotY(sw);
            out.push_back(makeBoxR(T2, a.pos + R * Vec3(0, 0.2f, -0.9f) + T1 * Vec3(0, 0, -1.2f) + T2 * Vec3(0, 0, -0.5f), Vec3(0.25f, 0.18f, 1.0f), skin));
            for (int k = 0; k < 4; k++) {
                float sx = k % 2 ? 0.45f : -0.45f, sz = k / 2 ? 0.55f : -0.55f;
                out.push_back(makeBoxR(R, a.pos + R * Vec3(sx, 0.1f, sz + std::sin(a.anim + k) * 0.1f), Vec3(0.18f, 0.2f, 0.25f), skin));
            }
            continue;
        }
        bool gull = a.type == AnimalType::Seagull;
        Vec4 body = gull ? Vec4(0.95f, 0.95f, 0.95f, matCode(MAT_STD)) : Vec4(0.45f, 0.47f, 0.52f, matCode(MAT_STD));
        Vec4 wingC = gull ? Vec4(0.7f, 0.72f, 0.76f, matCode(MAT_STD)) : Vec4(0.38f, 0.4f, 0.45f, matCode(MAT_STD));
        float s = gull ? 1.f : 0.7f;
        float flap = std::sin(a.anim) * 0.7f;
        Mat3 B = R * Mat3::rotX(-clampf(a.vel.y * 0.05f, -0.4f, 0.4f));
        out.push_back(makeBoxR(B, a.pos, Vec3(0.16f, 0.14f, 0.5f) * s, body));
        out.push_back(makeBoxR(B, a.pos + B * Vec3(0, 0.04f, 0.3f) * s, Vec3(0.1f, 0.1f, 0.12f) * s, body));
        for (int side = -1; side <= 1; side += 2) {
            Mat3 W = B * Mat3::rotZ(side * flap);
            out.push_back(makeBoxR(W, a.pos + W * Vec3(side * 0.4f, 0, 0) * s, Vec3(0.7f, 0.03f, 0.28f) * s, wingC));
        }
    }
}

}  // namespace tw
