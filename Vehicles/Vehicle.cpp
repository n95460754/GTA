#include "Vehicle.h"
#include "../Game/World.h"
#include <algorithm>

namespace tw {

//                         name           kind              len   wid   hgt   mass   acc   vmax  grip steer brake wheelbase
static const VehicleSpec kSpecs[] = {
    {"COMPACT",      VehicleKind::Car,  3.9f, 1.8f, 1.5f, 1100, 6.5f, 42.f, 7.5f, 0.62f, 13.f, 2.5f},
    {"SEDAN",        VehicleKind::Car,  4.7f, 1.9f, 1.5f, 1500, 7.0f, 48.f, 7.0f, 0.58f, 13.f, 2.8f},
    {"SPORTS",       VehicleKind::Car,  4.5f, 2.0f, 1.25f, 1350, 11.0f, 68.f, 9.0f, 0.55f, 16.f, 2.7f},
    {"MUSCLE",       VehicleKind::Car,  4.9f, 2.0f, 1.35f, 1650, 9.5f, 60.f, 6.0f, 0.55f, 13.f, 2.9f},
    {"SUV",          VehicleKind::Car,  4.9f, 2.1f, 1.9f, 2200, 6.5f, 46.f, 6.5f, 0.55f, 12.f, 3.0f},
    {"PICKUP",       VehicleKind::Car,  5.4f, 2.1f, 1.9f, 2300, 6.0f, 44.f, 6.0f, 0.52f, 12.f, 3.3f},
    {"VAN",          VehicleKind::Car,  5.2f, 2.1f, 2.4f, 2600, 5.0f, 38.f, 5.5f, 0.5f, 11.f, 3.2f},
    {"BOX TRUCK",    VehicleKind::Car,  8.0f, 2.5f, 3.4f, 7000, 3.2f, 30.f, 5.0f, 0.45f, 9.f, 4.8f},
    {"CITY BUS",     VehicleKind::Car, 11.0f, 2.6f, 3.2f, 11000, 2.8f, 27.f, 5.0f, 0.42f, 8.f, 6.5f},
    {"TAXI",         VehicleKind::Car,  4.7f, 1.9f, 1.5f, 1500, 7.0f, 48.f, 7.0f, 0.58f, 13.f, 2.8f},
    {"POLICE CRUISER", VehicleKind::Car, 4.9f, 2.0f, 1.55f, 1700, 9.5f, 60.f, 8.0f, 0.58f, 15.f, 2.9f},
    {"AMBULANCE",    VehicleKind::Car,  6.0f, 2.3f, 2.8f, 3500, 5.5f, 42.f, 5.5f, 0.5f, 11.f, 3.6f},
    {"MOTORCYCLE",   VehicleKind::Bike, 2.1f, 0.8f, 1.2f, 220, 10.f, 62.f, 10.f, 0.6f, 15.f, 1.4f},
    {"SPEEDBOAT",    VehicleKind::Boat, 7.0f, 2.6f, 1.6f, 1800, 7.0f, 34.f, 2.2f, 0.5f, 4.f, 4.0f},
    {"HELICOPTER",   VehicleKind::Heli, 9.0f, 2.4f, 3.0f, 2400, 9.0f, 55.f, 1.5f, 1.0f, 6.f, 4.0f},
    {"CONVERTIBLE",  VehicleKind::Car,  5.0f, 2.0f, 1.25f, 1700, 8.5f, 56.f, 6.5f, 0.55f, 13.f, 3.0f},
    {"ARMORED TRUCK", VehicleKind::Car, 6.2f, 2.4f, 2.7f, 6500, 4.0f, 34.f, 5.5f, 0.48f, 10.f, 3.8f},
};
static_assert(sizeof(kSpecs) / sizeof(kSpecs[0]) == (size_t)VehicleClass::Count, "spec table size");

const VehicleSpec& vehicleSpec(VehicleClass c) { return kSpecs[(int)c]; }

Vec3 randomCarColor(Rng& rng) {
    static const Vec3 cols[] = {{0.9f, 0.9f, 0.9f}, {0.08f, 0.08f, 0.09f}, {0.55f, 0.56f, 0.58f}, {0.6f, 0.08f, 0.1f}, {0.1f, 0.2f, 0.5f},
                                {0.85f, 0.6f, 0.1f}, {0.15f, 0.4f, 0.3f}, {0.3f, 0.65f, 0.8f}, {0.9f, 0.4f, 0.55f}, {0.35f, 0.3f, 0.28f}};
    return cols[rng.irange(0, 9)];
}

int vehicleCircles(const Vehicle& v, Vec3* c, float& radius) {
    const VehicleSpec& s = v.spec();
    radius = s.width * 0.5f;
    Vec3 f = v.forward();
    int n = s.length > 6.f ? 4 : (s.length > 3.f ? 3 : 2);
    float span = s.length * 0.5f - radius;
    for (int i = 0; i < n; i++) {
        float t = n == 1 ? 0.f : -span + 2.f * span * i / (n - 1);
        c[i] = v.pos + f * t;
    }
    return n;
}

static void applyDamage(Vehicle& v, World& w, float impact, const Vec3& normalWorld) {
    if (impact < 2.5f || v.hitCooldown > 0) return;
    float dmg = impact * impact * 1.6f;
    v.health -= dmg;
    v.hitCooldown = 0.25f;
    v.lastImpact = impact;
    Vec3 local(dot(normalWorld, v.right()), 0, dot(normalWorld, v.forward()));
    int side = std::fabs(local.z) > std::fabs(local.x) ? (local.z < 0 ? 0 : 1) : (local.x > 0 ? 2 : 3);
    v.dent[side] = std::min(1.f, v.dent[side] + impact * 0.03f);
    if (impact > 5.f) w.sound(SoundType::Crash, v.pos, std::min(1.f, impact / 20.f));
    for (int i = 0; i < (int)std::min(12.f, impact); i++)
        w.emit(v.pos + Vec3(0, 0.6f, 0) - normalWorld * 1.0f, Vec3(w.rng.range(-3, 3), w.rng.range(1, 4), w.rng.range(-3, 3)), Vec3(3.f, 2.2f, 0.8f), 0.4f, 0.08f, true, 9.8f);
    if (v.health <= 0 && !v.destroyed) {
        v.destroyed = true;
        v.health = 0;
        w.explosion(v.pos + Vec3(0, 1, 0));
    }
}

void stepVehiclePhysics(Vehicle& v, World& w, float dt) {
    if (!v.active) return;
    const VehicleSpec& s = v.spec();
    v.hitCooldown = std::max(0.f, v.hitCooldown - dt);
    bool dead = v.destroyed || v.health < 120.f;
    VehicleControls c = v.ctl;
    if (dead || v.driver == Driver::None) { c.throttle = 0; c.lift = -1; if (v.driver == Driver::None) c.brake = 0.3f; }
    v.engineOn = !dead && v.driver != Driver::None;

    if (s.kind == VehicleKind::Heli) {
        Vec3 f = v.forward();
        float ground = w.city.groundHeight(v.pos.x, v.pos.z);
        ground = std::max(ground, w.col.supportHeight(v.pos.x, v.pos.z, 2.f, v.pos.y + 0.5f, ground));
        float spin = v.engineOn ? 1.f : 0.f;
        v.rotor = approach(v.rotor, spin, dt * 0.35f);
        float liftPower = v.rotor > 0.95f ? 1.f : 0.f;
        float targetPitch = (c.throttle - c.brake) * 0.28f;
        float targetRoll = -c.steer * 0.12f;
        v.pitch = lerpf(v.pitch, targetPitch, 1.f - std::exp(-dt * 3.f));
        v.roll = lerpf(v.roll, targetRoll, 1.f - std::exp(-dt * 3.f));
        v.yawRate = lerpf(v.yawRate, -c.steer * 1.2f * liftPower, 1.f - std::exp(-dt * 4.f));
        v.yaw = wrapAngle(v.yaw + v.yawRate * dt);
        Vec3 acc = f * (v.pitch * 28.f * liftPower);
        float vy = c.lift * 8.f * liftPower;
        v.vel.x += acc.x * dt; v.vel.z += acc.z * dt;
        v.vel.x *= std::exp(-dt * 0.5f); v.vel.z *= std::exp(-dt * 0.5f);
        if (liftPower > 0) v.vel.y = lerpf(v.vel.y, vy, 1.f - std::exp(-dt * 2.f));
        else v.vel.y -= 9.8f * dt;
        float sp = std::sqrt(v.vel.x * v.vel.x + v.vel.z * v.vel.z);
        if (sp > s.maxSpeed) { v.vel.x *= s.maxSpeed / sp; v.vel.z *= s.maxSpeed / sp; }
        v.pos += v.vel * dt;
        v.pos.y = std::min(v.pos.y, 420.f);
        if (v.pos.y < ground) {
            float impact = -v.vel.y;
            v.pos.y = ground;
            if (impact > 7.f) applyDamage(v, w, impact * 1.5f, Vec3(0, 1, 0));
            v.vel.y = 0;
            v.vel.x *= std::exp(-dt * 6.f); v.vel.z *= std::exp(-dt * 6.f);
        }
        Vec3 n;
        Vec3 p = v.pos;
        if (w.col.pushCircle(p, 4.f, v.pos.y + 0.5f, v.pos.y + 3.f, &n)) {
            float imp = -dot(v.vel, n);
            v.pos = p;
            if (imp > 0) { v.vel -= n * imp * 1.3f; applyDamage(v, w, imp * 2.f, n); }
        }
        if (w.city.isWater(v.pos.x, v.pos.z) && v.pos.y < City::WATER_Y + 0.3f && !v.destroyed) { v.sinking = true; }
        if (v.sinking) { v.sinkTimer += dt; v.pos.y -= dt * 0.6f; if (v.sinkTimer > 4.f) v.destroyed = true; }
        return;
    }

    Vec3 f = v.forward(), r = v.right();
    float vLong = dot(v.vel, f), vLat = dot(v.vel, r);
    float accel = s.accel * (1.f + 0.18f * v.engineLevel);
    float vmax = s.maxSpeed * (1.f + 0.06f * v.engineLevel);
    v.braking = false;

    if (s.kind == VehicleKind::Boat) {
        float lvl;
        bool water = w.city.isWater(v.pos.x, v.pos.z, &lvl);
        float throttle = c.throttle - c.brake * 0.5f;
        if (water) vLong += throttle * accel * (1.f - clampf(std::fabs(vLong) / vmax, 0.f, 1.f)) * dt;
        vLong *= std::exp(-dt * (water ? 0.35f : 4.f));
        vLat *= std::exp(-dt * s.grip);
        float steerEff = clampf(std::fabs(vLong) / 6.f, 0.f, 1.f) * (vLong >= 0 ? 1.f : -1.f);
        v.yawRate = lerpf(v.yawRate, -c.steer * 0.9f * steerEff, 1.f - std::exp(-dt * 3.f));
        v.yaw = wrapAngle(v.yaw + v.yawRate * dt);
        Vec3 f2 = forwardFromYaw(v.yaw), r2 = rightFromYaw(v.yaw);
        v.vel = f2 * vLong + r2 * vLat;
        Vec3 np = v.pos + v.vel * dt;
        float lvl2;
        if (!w.city.isWater(np.x + f2.x * s.length * 0.4f, np.z + f2.z * s.length * 0.4f, &lvl2) && water) {
            applyDamage(v, w, std::fabs(vLong), -f2);
            v.vel = v.vel * -0.3f;
        } else v.pos = np;
        float t = w.time;
        v.pos.y = (water ? lvl : City::LAND_Y) + 0.15f + std::sin(t * 1.7f + v.pos.x * 0.05f) * 0.12f;
        v.pitch = -clampf(vLong / vmax, 0.f, 1.f) * 0.12f + std::sin(t * 1.3f + v.pos.z * 0.04f) * 0.03f;
        v.roll = v.yawRate * 0.25f + std::sin(t * 1.1f) * 0.03f;
        v.rpm = clampf(std::fabs(vLong) / vmax, 0.f, 1.f);
        return;
    }

    // ---- Car / bike ----
    if (c.throttle > 0) {
        if (vLong < -0.5f) { vLong = approach(vLong, 0, s.brake * c.throttle * dt); v.braking = true; }
        else {
            float k = clampf(vLong / vmax, 0.f, 1.f);
            vLong += c.throttle * accel * (1.f - k * k) * dt;
        }
    }
    if (c.brake > 0) {
        if (vLong > 0.5f) { vLong = approach(vLong, 0, s.brake * c.brake * dt); v.braking = true; }
        else { vLong -= c.brake * accel * 0.6f * dt; vLong = std::max(vLong, -vmax * 0.3f); }
    }
    if (c.handbrake) { vLong = approach(vLong, 0, 4.f * dt); v.braking = true; }
    if (c.throttle == 0 && c.brake == 0) vLong = approach(vLong, 0, 0.9f * dt);
    vLong -= vLong * (0.02f + 0.0009f * std::fabs(vLong)) * dt;

    float wetGrip = 1.f - 0.25f * w.env.wet;
    float grip = s.grip * wetGrip * (c.handbrake ? 0.22f : 1.f);
    vLat *= std::exp(-grip * dt);
    float steerTarget = c.steer * s.steerMax / (1.f + std::fabs(vLong) * 0.045f);
    v.steerAngle = approach(v.steerAngle, steerTarget, dt * 3.5f);
    float targetYawRate = -vLong * std::tan(v.steerAngle) / s.wheelbase;  // steer > 0 turns right (negative yaw)
    if (c.handbrake) targetYawRate *= 1.35f;
    v.yawRate = lerpf(v.yawRate, targetYawRate, 1.f - std::exp(-dt * 9.f));
    v.yaw = wrapAngle(v.yaw + v.yawRate * dt);
    Vec3 f2 = forwardFromYaw(v.yaw), r2 = rightFromYaw(v.yaw);
    v.vel = f2 * vLong + r2 * vLat;

    float lvl;
    bool inWater = w.city.isWater(v.pos.x, v.pos.z, &lvl) && !w.city.onBridge(v.pos.x, v.pos.z);
    if (inWater && lvl > -0.1f) { inWater = false; v.vel = v.vel * std::exp(-dt * 1.2f); }  // marsh ponds: bog down, don't sink
    if (inWater) {
        v.sinking = true;
        v.vel = v.vel * std::exp(-dt * 2.5f);
    }
    v.pos += v.vel * dt;
    float ground = w.city.groundHeight(v.pos.x, v.pos.z);
    if (v.sinking) {
        v.sinkTimer += dt;
        v.pos.y = std::max(lvl - 2.5f, v.pos.y - dt * 0.5f);
        if (v.sinkTimer > 5.f && !v.destroyed) { v.destroyed = true; v.health = 0; }
    } else {
        v.pos.y = lerpf(v.pos.y, ground, 1.f - std::exp(-dt * 20.f));
    }

    // Static collisions: move the whole car out along the accumulated penetration.
    Vec3 cs[4]; float rad;
    int n = vehicleCircles(v, cs, rad);
    Vec3 totalPush(0, 0, 0);
    for (int i = 0; i < n; i++) {
        Vec3 p = cs[i] + totalPush;
        Vec3 nrm;
        Vec3 before = p;
        if (w.col.pushCircle(p, rad, v.pos.y + 0.3f, v.pos.y + s.height, &nrm)) totalPush += p - before;
    }
    if (length2(totalPush) > 1e-6f) {
        v.pos += totalPush;
        Vec3 nrm = normalize(totalPush);
        float vn = dot(v.vel, nrm);
        if (vn < 0) {
            v.vel -= nrm * vn * 1.25f;
            v.vel = v.vel * 0.85f;
            applyDamage(v, w, -vn, nrm);
            v.yawRate *= 0.5f;
        }
    }
    float sp = dot(v.vel, f2);
    v.rpm = clampf(std::fabs(sp) / vmax * 4.f - std::floor(std::fabs(sp) / vmax * 4.f) * 0.7f, 0.05f, 1.f);
    if (c.throttle > 0 && std::fabs(sp) < 1.f) v.rpm = 0.5f;
    float latN = clampf(vLat * 0.02f, -0.08f, 0.08f);
    if (s.kind == VehicleKind::Bike) v.roll = lerpf(v.roll, clampf(v.yawRate * std::fabs(vLong) * 0.05f, -0.6f, 0.6f), 1.f - std::exp(-dt * 6.f));
    else v.roll = lerpf(v.roll, -latN + v.yawRate * 0.02f * std::fabs(vLong) * 0.1f, 1.f - std::exp(-dt * 6.f));
    float accLong = (c.throttle - c.brake) * 0.03f;
    v.pitch = lerpf(v.pitch, -accLong, 1.f - std::exp(-dt * 5.f));
    // Skid marks / tyre smoke when drifting hard.
    if (std::fabs(vLat) > 5.f && w.rng.chance(dt * 20.f))
        w.emit(v.pos - f2 * (s.length * 0.4f), Vec3(0, 0.6f, 0), Vec3(0.75f, 0.75f, 0.75f), 1.2f, 0.6f, false, -0.3f);
    // Smoke and fire from damage.
    if (v.health < 400.f && !v.sinking && w.rng.chance(dt * 12.f))
        w.emit(v.pos + f2 * (s.length * 0.35f) + Vec3(0, s.height * 0.8f, 0), Vec3(0, 1.5f, 0), v.health < 200.f ? Vec3(0.15f, 0.15f, 0.15f) : Vec3(0.55f, 0.55f, 0.55f), 2.f, 0.7f, false, -0.5f);
    if (v.health < 180.f && !v.destroyed) {
        v.burnTimer += dt;
        if (w.rng.chance(dt * 25.f)) w.emit(v.pos + f2 * (s.length * 0.35f) + Vec3(0, s.height * 0.7f, 0), Vec3(w.rng.range(-0.5f, 0.5f), 2.f, 0), Vec3(3.5f, 1.4f, 0.3f), 0.5f, 0.45f, true, -1.f);
        if (v.burnTimer > 8.f) { v.destroyed = true; v.health = 0; w.explosion(v.pos + Vec3(0, 1, 0)); }
    }
}

void resolveVehicleCollisions(World& w) {
    auto& vs = w.vehicles;
    int N = (int)vs.size();
    for (int i = 0; i < N; i++) {
        Vehicle& a = vs[i];
        if (!a.active || a.spec().kind == VehicleKind::Heli) continue;
        for (int j = i + 1; j < N; j++) {
            Vehicle& b = vs[j];
            if (!b.active || b.spec().kind == VehicleKind::Heli) continue;
            if (dist2XZ(a.pos, b.pos) > 14.f * 14.f) continue;
            if (std::fabs(a.pos.y - b.pos.y) > 2.5f) continue;
            Vec3 ca[4], cb[4]; float ra, rb;
            int na = vehicleCircles(a, ca, ra), nb = vehicleCircles(b, cb, rb);
            Vec3 bestN; float bestPen = 0;
            for (int p = 0; p < na; p++)
                for (int q = 0; q < nb; q++) {
                    Vec3 d = ca[p] - cb[q]; d.y = 0;
                    float dl = length(d), pen = ra + rb - dl;
                    if (pen > bestPen) { bestPen = pen; bestN = dl > 1e-4f ? d / dl : Vec3(1, 0, 0); }
                }
            if (bestPen <= 0) continue;
            float ma = a.spec().mass * (a.parked ? 3.f : 1.f), mb = b.spec().mass * (b.parked ? 3.f : 1.f);
            float wa = mb / (ma + mb), wb = ma / (ma + mb);
            a.pos += bestN * (bestPen * wa); b.pos -= bestN * (bestPen * wb);
            float rel = dot(a.vel - b.vel, bestN);
            if (rel < 0) {
                float jimp = -(1.f + 0.3f) * rel / (1.f / ma + 1.f / mb);
                a.vel += bestN * (jimp / ma); b.vel -= bestN * (jimp / mb);
                applyDamage(a, w, -rel * wa * 1.4f, -bestN * -1.f);
                applyDamage(b, w, -rel * wb * 1.4f, bestN * -1.f);
                if (a.parked && -rel > 1.f) a.parked = false;
                if (b.parked && -rel > 1.f) b.parked = false;
                if (w.player.vehicle == i || w.player.vehicle == j) {
                    int other = w.player.vehicle == i ? j : i;
                    Vehicle& o = vs[other];
                    if (-rel > 4.f) {
                        if (o.cls == VehicleClass::Police) reportCrime(w, o.pos, 2.0f, true, "RAMMED A COP");
                        else if (o.driver == Driver::Traffic) reportCrime(w, o.pos, 0.6f, false, "HIT AND RUN");
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Visuals
namespace {
struct VB {
    const Vehicle& v;
    std::vector<BoxInstance>& out;
    Mat3 R;
    Vec3 origin;
    void box(const Vec3& local, const Vec3& size, const Vec4& col, const Mat3& extra = Mat3()) {
        out.push_back(makeBoxR(R * extra, origin + R * local, size, col));
    }
};
inline Vec4 P(const Vec3& c, int m = MAT_PAINT) { return Vec4(c.x, c.y, c.z, matCode(m)); }
}  // namespace

void buildVehicleVisual(const Vehicle& v, std::vector<BoxInstance>& out, bool interior, float time) {
    const VehicleSpec& s = v.spec();
    Mat3 R = Mat3::rotY(v.yaw) * Mat3::rotX(v.pitch) * Mat3::rotZ(v.roll);
    VB b{v, out, R, v.pos};
    float L = s.length, W = s.width, H = s.height;
    float dmg = 1.f - clampf((1000.f - v.health) / 1400.f, 0.f, 0.6f);
    Vec3 body = v.destroyed ? Vec3(0.08f, 0.07f, 0.07f) : v.color * dmg;
    Vec3 dark(0.05f, 0.05f, 0.06f);
    Vec4 glass = P(Vec3(0.25f, 0.3f, 0.35f), MAT_GLASS);
    bool night = v.lightsOn && !v.destroyed;
    Vec4 head = P(night ? Vec3(3.2f, 3.0f, 2.6f) : Vec3(0.9f, 0.9f, 0.85f), night ? MAT_EMISSIVE : MAT_GLASS);
    Vec4 tail = P(v.braking ? Vec3(3.5f, 0.15f, 0.1f) : (night ? Vec3(1.6f, 0.05f, 0.05f) : Vec3(0.5f, 0.05f, 0.05f)), MAT_EMISSIVE);

    if (s.kind == VehicleKind::Heli) {
        b.box(Vec3(0, 1.4f, 0.8f), Vec3(2.2f, 1.9f, 4.0f), P(body));
        b.box(Vec3(0, 1.6f, 2.6f), Vec3(1.9f, 1.4f, 1.2f), glass);
        b.box(Vec3(0, 1.7f, -3.0f), Vec3(0.45f, 0.45f, 4.5f), P(body));
        b.box(Vec3(0, 2.4f, -5.1f), Vec3(0.2f, 1.6f, 0.9f), P(body));
        for (int sd = -1; sd <= 1; sd += 2) {
            b.box(Vec3(sd * 1.1f, 0.1f, 0.6f), Vec3(0.12f, 0.12f, 4.2f), P(dark, MAT_METAL));
            b.box(Vec3(sd * 1.0f, 0.35f, 1.6f), Vec3(0.1f, 0.5f, 0.1f), P(dark, MAT_METAL));
            b.box(Vec3(sd * 1.0f, 0.35f, -0.4f), Vec3(0.1f, 0.5f, 0.1f), P(dark, MAT_METAL));
        }
        b.box(Vec3(0, 2.55f, 0.6f), Vec3(0.3f, 0.4f, 0.3f), P(dark, MAT_METAL));
        float ang = time * 25.f * v.rotor;
        for (int k = 0; k < 2; k++) b.box(Vec3(0, 2.78f, 0.6f), Vec3(0.35f, 0.05f, 10.5f), P(Vec3(0.12f, 0.12f, 0.12f), MAT_METAL), Mat3::rotY(ang + k * PI * 0.5f));
        b.box(Vec3(0.25f, 2.4f, -5.1f), Vec3(0.05f, 1.8f, 0.2f), P(Vec3(0.12f, 0.12f, 0.12f), MAT_METAL), Mat3::rotX(time * 40.f * v.rotor));
        if (v.cls == VehicleClass::Helicopter && v.sirenOn) {
            b.box(Vec3(0, 0.35f, 2.9f), Vec3(0.5f, 0.4f, 0.5f), P(Vec3(4, 4, 3.6f), MAT_EMISSIVE));
        }
        bool blink = std::fmod(time, 1.2f) < 0.15f;
        b.box(Vec3(0, 3.2f, -5.1f), Vec3(0.2f, 0.2f, 0.2f), P(blink ? Vec3(4, 0.2f, 0.2f) : Vec3(0.4f, 0, 0), MAT_EMISSIVE));
        return;
    }
    if (s.kind == VehicleKind::Boat) {
        b.box(Vec3(0, 0.45f, -0.4f), Vec3(W, 0.9f, L * 0.8f), P(Vec3(0.95f, 0.95f, 0.95f)));
        b.box(Vec3(0, 0.55f, L * 0.38f), Vec3(W * 0.7f, 0.7f, L * 0.3f), P(Vec3(0.95f, 0.95f, 0.95f)), Mat3::rotX(-0.25f));
        b.box(Vec3(0, 0.2f, 0), Vec3(W * 1.01f, 0.25f, L * 0.9f), P(v.color));
        b.box(Vec3(0, 1.25f, 0.6f), Vec3(W * 0.8f, 0.6f, 0.08f), glass, Mat3::rotX(0.5f));
        b.box(Vec3(0, 0.95f, -0.6f), Vec3(1.0f, 0.6f, 1.0f), P(Vec3(0.2f, 0.18f, 0.16f), MAT_STD));
        b.box(Vec3(0, 0.7f, -L * 0.48f), Vec3(0.6f, 1.0f, 0.6f), P(dark, MAT_METAL));
        return;
    }
    if (s.kind == VehicleKind::Bike) {
        b.box(Vec3(0, 0.75f, 0.1f), Vec3(0.35f, 0.4f, 1.3f), P(body));
        b.box(Vec3(0, 0.95f, -0.3f), Vec3(0.3f, 0.12f, 0.7f), P(dark, MAT_STD));
        b.box(Vec3(0, 1.05f, 0.7f), Vec3(0.7f, 0.06f, 0.06f), P(dark, MAT_METAL));
        b.box(Vec3(0, 0.35f, 0.75f), Vec3(0.15f, 0.65f, 0.65f), P(dark, MAT_STD), Mat3::rotY(v.steerAngle));
        b.box(Vec3(0, 0.35f, -0.75f), Vec3(0.18f, 0.65f, 0.65f), P(dark, MAT_STD));
        b.box(Vec3(0, 0.9f, 0.95f), Vec3(0.2f, 0.15f, 0.1f), head);
        b.box(Vec3(0, 0.8f, -1.05f), Vec3(0.2f, 0.1f, 0.05f), tail);
        return;
    }
    // ---- Cars ----
    float clearance = 0.32f;
    float lowH = H * 0.45f;
    float cabLen = L * 0.5f, cabOff = -L * 0.05f;
    bool boxy = v.cls == VehicleClass::Van || v.cls == VehicleClass::Truck || v.cls == VehicleClass::Bus || v.cls == VehicleClass::Ambulance || v.cls == VehicleClass::Armored;
    bool convertible = v.cls == VehicleClass::Convertible;
    if (v.cls == VehicleClass::Sports) { cabLen = L * 0.38f; cabOff = -L * 0.08f; }
    if (v.cls == VehicleClass::Pickup) { cabLen = L * 0.32f; cabOff = L * 0.08f; }
    float frontDent = v.dent[0] * 0.5f, rearDent = v.dent[1] * 0.4f;
    // Lower body (split in 3 so police can be two-tone and dents shorten the ends).
    Vec3 c2 = v.cls == VehicleClass::Police ? Vec3(0.06f, 0.06f, 0.08f) : body;
    if (v.destroyed) c2 = body;
    float midLen = L * 0.4f;
    float frontLen = L * 0.3f - frontDent, rearLen = L * 0.3f - rearDent;
    // Lower body: full-width sill + slightly narrower shoulder = bevelled profile.
    float sillH = lowH * 0.58f, shH = lowH - sillH;
    auto bodySeg = [&](float z, float len, const Vec3& col, float drop) {
        b.box(Vec3(0, clearance + sillH * 0.5f, z), Vec3(W, sillH, len), P(col));
        b.box(Vec3(0, clearance + sillH + shH * 0.5f - drop * 0.5f, z), Vec3(W * 0.94f, shH - drop, len * 0.98f), P(col));
    };
    bodySeg(0, midLen, c2, 0);
    bodySeg(midLen * 0.5f + frontLen * 0.5f, frontLen, body, frontDent * 0.2f + (boxy ? 0.f : 0.05f));
    bodySeg(-midLen * 0.5f - rearLen * 0.5f, rearLen, body, 0.02f);
    Vec3 trim = boxy ? Vec3(0.15f, 0.15f, 0.16f) : body * 0.5f + Vec3(0.03f, 0.03f, 0.03f);
    float fz0 = L * 0.5f - frontDent, rz0 = -L * 0.5f + rearDent;
    b.box(Vec3(0, clearance + 0.13f, fz0 + 0.04f), Vec3(W * 1.01f, 0.26f, 0.2f), P(trim, MAT_STD));
    b.box(Vec3(0, clearance + 0.13f, rz0 - 0.04f), Vec3(W * 1.01f, 0.26f, 0.2f), P(trim, MAT_STD));
    b.box(Vec3(0, clearance + lowH * 0.5f, fz0 + 0.03f), Vec3(W * 0.42f, lowH * 0.3f, 0.04f), P(Vec3(0.03f, 0.03f, 0.035f), MAT_METAL));
    b.box(Vec3(0, clearance + 0.3f, fz0 + 0.15f), Vec3(0.5f, 0.12f, 0.02f), P(Vec3(0.92f, 0.92f, 0.88f), MAT_STD));
    b.box(Vec3(0, clearance + 0.36f, rz0 - 0.15f), Vec3(0.5f, 0.12f, 0.02f), P(Vec3(0.92f, 0.92f, 0.88f), MAT_STD));
    b.box(Vec3(-W * 0.3f, clearance + 0.05f, rz0 - 0.05f), Vec3(0.08f, 0.08f, 0.2f), P(Vec3(0.5f, 0.5f, 0.52f), MAT_METAL));  // exhaust
    for (int sd = -1; sd <= 1; sd += 2) {
        b.box(Vec3(sd * (W * 0.5f + 0.005f), clearance + 0.07f, 0), Vec3(0.03f, 0.14f, L * 0.62f), P(dark, MAT_STD));
        b.box(Vec3(sd * (W * 0.5f + 0.006f), clearance + lowH * 0.5f, cabOff + cabLen * 0.02f), Vec3(0.012f, lowH * 0.75f, 0.025f), P(body * 0.35f, MAT_STD));
        if (!boxy) b.box(Vec3(sd * (W * 0.47f + 0.006f), clearance + sillH + 0.02f, 0), Vec3(0.012f, 0.03f, L * 0.75f), P(body * 0.6f, MAT_STD));
    }
    if (boxy) {
        float bodyLen = v.cls == VehicleClass::Van ? L * 0.75f : L * 0.82f;
        float zoff = -(L - bodyLen) * 0.5f;
        Vec3 bc = v.cls == VehicleClass::Bus ? Vec3(0.95f, 0.75f, 0.15f) : body;
        if (v.cls == VehicleClass::Ambulance) bc = Vec3(0.95f, 0.95f, 0.95f);
        if (v.cls == VehicleClass::Armored) bc = v.destroyed ? body : Vec3(0.32f, 0.36f, 0.34f);
        b.box(Vec3(0, clearance + lowH + (H - lowH - clearance) * 0.5f, zoff), Vec3(W, H - lowH - clearance, bodyLen), P(bc));
        b.box(Vec3(0, clearance + lowH + (H - lowH - clearance) * 0.55f, zoff + bodyLen * 0.5f + 0.02f), Vec3(W * 0.9f, (H - lowH) * 0.4f, 0.06f), glass);
        b.box(Vec3(W * 0.5f + 0.01f, clearance + lowH + (H - lowH) * 0.55f, zoff), Vec3(0.04f, (H - lowH) * 0.3f, bodyLen * 0.85f), glass);
        b.box(Vec3(-W * 0.5f - 0.01f, clearance + lowH + (H - lowH) * 0.55f, zoff), Vec3(0.04f, (H - lowH) * 0.3f, bodyLen * 0.85f), glass);
        b.box(Vec3(0, H + 0.02f, zoff), Vec3(W * 0.96f, 0.06f, bodyLen * 0.97f), P(bc * 0.85f));
        if (v.cls == VehicleClass::Ambulance) b.box(Vec3(0, clearance + lowH + 0.3f, zoff), Vec3(W * 1.01f, 0.3f, bodyLen * 0.98f), P(Vec3(0.85f, 0.1f, 0.1f)));
        if (v.cls == VehicleClass::Armored) {
            b.box(Vec3(0, clearance + lowH + 0.45f, zoff), Vec3(W * 1.01f, 0.18f, bodyLen * 0.98f), P(Vec3(0.75f, 0.62f, 0.15f)));
            float rz = zoff - bodyLen * 0.5f - 0.03f;
            float open = v.looted ? 1.f : 0.f;
            for (int sd = -1; sd <= 1; sd += 2)  // rear vault doors swing open when looted
                b.box(Vec3(sd * (W * 0.25f + open * W * 0.3f), clearance + lowH + 0.6f, rz - open * W * 0.22f), Vec3(W * 0.48f, H - lowH - 0.5f, 0.06f), P(bc * 0.8f, MAT_METAL), Mat3::rotY(open * sd * 1.3f));
            b.box(Vec3(0, H + 0.08f, zoff + bodyLen * 0.3f), Vec3(0.4f, 0.12f, 0.4f), P(Vec3(2.5f, 1.6f, 0.2f), MAT_EMISSIVE));
        }
        for (int sd = -1; sd <= 1; sd += 2) b.box(Vec3(sd * (W * 0.5f + 0.12f), clearance + lowH + 0.5f, zoff + bodyLen * 0.5f - 0.2f), Vec3(0.1f, 0.3f, 0.08f), P(dark, MAT_STD));
    } else if (convertible) {
        float baseY = clearance + lowH;
        float cabF = cabOff + cabLen * 0.5f;
        auto slab = [&](float z1, float y1, float z2, float y2, float width, float thick, const Vec4& c) {
            float dz = z2 - z1, dy = y2 - y1, len = std::sqrt(dz * dz + dy * dy);
            b.box(Vec3(0, (y1 + y2) * 0.5f, (z1 + z2) * 0.5f), Vec3(width, thick, len), c, Mat3::rotX(std::atan2(-dy, dz)));
        };
        slab(cabF, baseY, cabF - 0.35f, baseY + 0.45f, W * 0.82f, 0.04f, glass);  // short raked windscreen
        Vec4 leather = P(Vec3(0.55f, 0.32f, 0.2f), MAT_STD);
        b.box(Vec3(0, baseY - 0.12f, cabOff), Vec3(W * 0.84f, 0.05f, cabLen * 0.95f), P(Vec3(0.08f, 0.07f, 0.07f), MAT_STD));  // open tub
        for (int row = 0; row < 2; row++)
            for (int sd = -1; sd <= 1; sd += 2) {
                float z = cabOff + (row == 0 ? 0.05f : -0.75f);
                b.box(Vec3(sd * W * 0.22f, baseY + 0.02f, z), Vec3(0.55f, 0.2f, 0.55f), leather);
                b.box(Vec3(sd * W * 0.22f, baseY + 0.3f, z - 0.3f), Vec3(0.55f, 0.6f, 0.12f), leather);
            }
        b.box(Vec3(0, baseY + 0.05f, cabOff - cabLen * 0.55f), Vec3(W * 0.86f, 0.18f, 0.5f), P(Vec3(0.12f, 0.1f, 0.1f), MAT_STD));  // folded top
        b.box(Vec3(0, baseY - 0.05f, cabF - 0.2f), Vec3(W * 0.84f, 0.2f, 0.25f), P(Vec3(0.06f, 0.06f, 0.06f), MAT_STD));      // dash
    } else {
        float baseY = clearance + lowH, topY = H;
        float cabF = cabOff + cabLen * 0.5f, cabB = cabOff - cabLen * 0.5f;
        float roofF = cabOff + cabLen * (v.cls == VehicleClass::Sports ? 0.06f : 0.18f);
        float roofB = cabOff - cabLen * (v.cls == VehicleClass::Sports ? 0.2f : 0.28f);
        if (v.cls == VehicleClass::SUV || v.cls == VehicleClass::Pickup) { roofF = cabOff + cabLen * 0.3f; roofB = cabB + 0.1f; }
        Vec3 roofCol = v.cls == VehicleClass::Police ? Vec3(0.92f, 0.92f, 0.92f) : body;
        auto slab = [&](float x, float z1, float y1, float z2, float y2, float width, float thick, const Vec4& c) {
            float dz = z2 - z1, dy = y2 - y1, len = std::sqrt(dz * dz + dy * dy);
            b.box(Vec3(x, (y1 + y2) * 0.5f, (z1 + z2) * 0.5f), Vec3(width, thick, len), c, Mat3::rotX(std::atan2(-dy, dz)));
        };
        // Dark interior volume (seen through the glass), then glass, roof and pillars.
        b.box(Vec3(0, (baseY + topY) * 0.5f - 0.05f, (roofF + roofB) * 0.5f), Vec3(W * 0.8f, topY - baseY - 0.1f, roofF - roofB), P(Vec3(0.04f, 0.04f, 0.045f), MAT_STD));
        slab(0, cabF, baseY, roofF, topY - 0.05f, W * 0.8f, 0.05f, glass);
        slab(0, roofB, topY - 0.05f, cabB, baseY, W * 0.8f, 0.05f, glass);
        b.box(Vec3(0, topY - 0.04f, (roofF + roofB) * 0.5f), Vec3(W * 0.8f, 0.08f, roofF - roofB + 0.06f), P(roofCol));
        for (int sd = -1; sd <= 1; sd += 2) {
            float x = sd * W * 0.405f;
            slab(x, cabF, baseY, roofF, topY - 0.04f, 0.07f, 0.09f, P(body));
            slab(x, roofB, topY - 0.04f, cabB, baseY, 0.07f, 0.12f, P(body));
            b.box(Vec3(x, (baseY + topY) * 0.5f, (roofF + roofB) * 0.5f), Vec3(0.04f, (topY - baseY) * 0.8f, (roofF - roofB) + (cabLen - (roofF - roofB)) * 0.35f), glass);
            b.box(Vec3(x * 1.01f, (baseY + topY) * 0.5f, (roofF + roofB) * 0.5f), Vec3(0.05f, topY - baseY, 0.1f), P(body * 0.5f, MAT_STD));
            b.box(Vec3(sd * (W * 0.5f + 0.1f), baseY + 0.12f, cabF - 0.12f), Vec3(0.18f, 0.12f, 0.1f), P(body));
        }
        if (v.cls == VehicleClass::Pickup) {
            b.box(Vec3(0, clearance + lowH + 0.25f, -L * 0.3f), Vec3(W * 0.95f, 0.5f, L * 0.36f), P(body * 0.8f));
            b.box(Vec3(0, clearance + lowH + 0.3f, -L * 0.3f), Vec3(W * 0.8f, 0.42f, L * 0.33f), P(Vec3(0.08f, 0.08f, 0.08f), MAT_STD));
        }
        if (v.cls == VehicleClass::Sports) b.box(Vec3(0, baseY + 0.18f, rz0 + 0.25f), Vec3(W * 0.9f, 0.05f, 0.3f), P(body * 0.6f));
    }
    // Wheels: tyre, rim, hub; dark arch lip above each.
    float wy = 0.35f;
    float wz = s.wheelbase * 0.5f;
    for (int i = 0; i < 4; i++) {
        float sx = (i % 2 ? 1.f : -1.f) * (W * 0.5f - 0.1f);
        float sz = i < 2 ? wz : -wz;
        Mat3 wr = i < 2 ? Mat3::rotY(v.steerAngle) : Mat3();
        b.box(Vec3(sx, wy, sz), Vec3(0.26f, 0.62f, 0.7f), P(Vec3(0.05f, 0.05f, 0.05f), MAT_STD), wr);
        b.box(Vec3(sx, wy, sz), Vec3(0.26f, 0.7f, 0.56f), P(Vec3(0.05f, 0.05f, 0.05f), MAT_STD), wr);
        b.box(Vec3(sx * 1.03f, wy, sz), Vec3(0.24f, 0.42f, 0.42f), P(Vec3(0.62f, 0.63f, 0.66f), MAT_METAL), wr);
        b.box(Vec3(sx * 1.06f, wy, sz), Vec3(0.22f, 0.12f, 0.12f), P(Vec3(0.2f, 0.2f, 0.22f), MAT_METAL), wr);
        b.box(Vec3(sx * 1.04f, wy + 0.4f, sz), Vec3(0.12f, 0.1f, 0.9f), P(dark, MAT_STD));
    }
    // Lights
    float fz = L * 0.5f - frontDent + 0.01f, rz = -L * 0.5f + rearDent - 0.01f;
    float ly = clearance + lowH * 0.65f;
    for (int sd = -1; sd <= 1; sd += 2) {
        b.box(Vec3(sd * W * 0.33f, ly, fz), Vec3(W * 0.22f, 0.14f, 0.05f), head);
        b.box(Vec3(sd * W * 0.36f, ly, rz), Vec3(W * 0.2f, 0.14f, 0.05f), tail);
    }
    b.box(Vec3(0, clearance + 0.25f, fz), Vec3(W * 0.5f, 0.18f, 0.06f), P(dark, MAT_METAL));
    if (v.cls == VehicleClass::Police) {
        bool phase = std::fmod(time * 3.f, 1.f) < 0.5f;
        float on = v.sirenOn ? 1.f : 0.f;
        Vec3 red = phase ? Vec3(4.f, 0.2f, 0.2f) * on + Vec3(0.4f, 0.05f, 0.05f) : Vec3(0.4f, 0.05f, 0.05f);
        Vec3 blue = !phase ? Vec3(0.3f, 0.6f, 4.5f) * on + Vec3(0.05f, 0.05f, 0.4f) : Vec3(0.05f, 0.05f, 0.4f);
        float ry = clearance + H - clearance + 0.08f;
        b.box(Vec3(-0.35f, ry, cabOff), Vec3(0.6f, 0.16f, 0.3f), P(red, MAT_EMISSIVE));
        b.box(Vec3(0.35f, ry, cabOff), Vec3(0.6f, 0.16f, 0.3f), P(blue, MAT_EMISSIVE));
        b.box(Vec3(W * 0.5f + 0.01f, clearance + lowH * 0.6f, 0), Vec3(0.02f, 0.18f, midLen * 0.8f), P(Vec3(0.9f, 0.9f, 0.9f)));
    }
    if (v.cls == VehicleClass::Taxi) b.box(Vec3(0, H + 0.12f, cabOff), Vec3(0.9f, 0.25f, 0.35f), P(Vec3(2.5f, 2.2f, 0.6f), MAT_EMISSIVE));
    if (v.cls == VehicleClass::Ambulance) {
        bool phase = std::fmod(time * 3.f, 1.f) < 0.5f;
        b.box(Vec3(0, H + 0.1f, L * 0.35f), Vec3(1.2f, 0.15f, 0.25f), P(v.sirenOn && phase ? Vec3(4.f, 0.3f, 0.3f) : Vec3(0.5f, 0.1f, 0.1f), MAT_EMISSIVE));
    }
    if (interior) {
        // Dashboard, steering wheel and seats for the first-person driving camera.
        float dashY = clearance + lowH + 0.08f;
        b.box(Vec3(0, dashY, cabOff + cabLen * 0.42f), Vec3(W * 0.85f, 0.22f, 0.5f), P(Vec3(0.08f, 0.08f, 0.09f), MAT_STD));
        b.box(Vec3(-W * 0.22f, dashY + 0.12f, cabOff + cabLen * 0.36f), Vec3(0.24f, 0.06f, 0.06f), P(Vec3(0.3f, 1.4f, 1.8f), MAT_EMISSIVE));
        Mat3 sw = Mat3::rotX(-0.35f) * Mat3::rotZ(-v.steerAngle * 6.f);
        b.box(Vec3(-W * 0.22f, dashY + 0.12f, cabOff + cabLen * 0.27f), Vec3(0.38f, 0.38f, 0.04f), P(Vec3(0.05f, 0.05f, 0.05f), MAT_STD), sw);
        b.box(Vec3(-W * 0.22f, clearance + 0.35f, cabOff - cabLen * 0.1f), Vec3(0.5f, 0.15f, 0.5f), P(Vec3(0.15f, 0.12f, 0.1f), MAT_STD));
        b.box(Vec3(W * 0.22f, clearance + 0.35f, cabOff - cabLen * 0.1f), Vec3(0.5f, 0.15f, 0.5f), P(Vec3(0.15f, 0.12f, 0.1f), MAT_STD));
    }
}

}  // namespace tw
