// Ambient traffic: spawns around the player, follows lanes, obeys signals, keeps distance,
// yields to emergency vehicles, honks, and despawns when far away.
#include "AI.h"
#include <algorithm>

namespace tw {

bool trafficSignalGreen(const World& w, int node, bool alongX) {
    if (node < 0) return true;
    const RoadNode& n = w.city.nodes[node];
    if (!n.signal) return true;
    float phase = std::fmod(w.time + (float)((node * 7) % 24), 24.f);
    return alongX ? phase < 10.f : (phase >= 12.f && phase < 22.f);
}

VehicleClass pickTrafficClass(District d, Rng& rng, float hour) {
    float r = rng.f();
    switch (d) {
        case District::Downtown:
            if (r < 0.18f) return VehicleClass::Taxi;
            if (r < 0.24f && hour > 6 && hour < 22) return VehicleClass::Bus;
            if (r < 0.32f) return VehicleClass::Van;
            if (r < 0.42f) return VehicleClass::SUV;
            if (r < 0.48f) return VehicleClass::Sports;
            break;
        case District::OceanStrip: case District::Beach:
            if (r < 0.12f) return VehicleClass::Taxi;
            if (r < 0.28f) return VehicleClass::Sports;
            if (r < 0.38f) return VehicleClass::Muscle;
            if (r < 0.46f) return VehicleClass::Motorcycle;
            if (r < 0.58f) return VehicleClass::Convertible;
            break;
        case District::Port: case District::Industrial:
            if (r < 0.3f) return VehicleClass::Truck;
            if (r < 0.5f) return VehicleClass::Pickup;
            if (r < 0.62f) return VehicleClass::Van;
            break;
        case District::Swamp: case District::Forest: case District::Town:
            if (r < 0.35f) return VehicleClass::Pickup;
            if (r < 0.5f) return VehicleClass::SUV;
            break;
        default:
            if (r < 0.1f) return VehicleClass::SUV;
            if (r < 0.16f) return VehicleClass::Pickup;
            if (r < 0.2f) return VehicleClass::Motorcycle;
            break;
    }
    r = rng.f();
    return r < 0.45f ? VehicleClass::Sedan : r < 0.8f ? VehicleClass::Compact : r < 0.92f ? VehicleClass::SUV : VehicleClass::Muscle;
}

static Vec3 segDir(const World& w, int a, int b) { return normalize(w.city.nodes[b].pos - w.city.nodes[a].pos); }
static Vec3 laneRight(const Vec3& dir) { return Vec3(-dir.z, 0, dir.x); }

void placeOnSegment(World& w, Vehicle& v, int from, int to, float along) {
    Vec3 d = segDir(w, from, to);
    v.fromNode = from; v.toNode = to; v.nextNode = -1;
    v.pos = w.city.nodes[from].pos + d * along + laneRight(d) * v.lane;
    v.pos.y = w.city.groundHeight(v.pos.x, v.pos.z);
    v.yaw = yawFromDir(d);
}

static int chooseNext(World& w, const Vehicle& v, const Vec3* goal) {
    const RoadNode& B = w.city.nodes[v.toNode];
    int options[4], n = 0;
    for (int nb : B.nb) if (nb >= 0 && nb != v.fromNode) options[n++] = nb;
    if (n == 0) return v.fromNode;  // dead end: U-turn
    if (!goal) return options[w.rng.irange(0, n - 1)];
    int best = options[0]; float bd = 1e30f;
    for (int i = 0; i < n; i++) {
        float d = distXZ(w.city.nodes[options[i]].pos, *goal) + w.rng.range(0, 15.f);
        if (d < bd) { bd = d; best = options[i]; }
    }
    // Also consider turning back if the goal is behind us.
    if (distXZ(w.city.nodes[v.fromNode].pos, *goal) + 40.f < bd) return v.fromNode;
    return best;
}

static float obstacleDistance(World& w, const Vehicle& v, float range, bool& isPlayer, bool& emergencyBehind) {
    Vec3 f = v.forward(), r = v.right();
    float best = 1e9f;
    isPlayer = false; emergencyBehind = false;
    float halfL = v.spec().length * 0.5f;
    for (const Vehicle& o : w.vehicles) {
        if (!o.active || &o == &v) continue;
        Vec3 rel = o.pos - v.pos;
        if (std::fabs(rel.x) > range + 10 || std::fabs(rel.z) > range + 10 || std::fabs(rel.y) > 3) continue;
        float along = dot(rel, f), lat = dot(rel, r);
        float reach = (v.spec().width + o.spec().width) * 0.5f + 0.4f;
        if (along > 0 && along < range && std::fabs(lat) < reach) {
            float d = along - halfL - o.spec().length * 0.5f;
            if (d < best) { best = d; isPlayer = (&o == w.playerVehicle()); }
        }
        if (o.sirenOn && along < 0 && along > -35.f && std::fabs(lat) < 6.f && o.driver == Driver::Police) emergencyBehind = true;
    }
    auto checkPed = [&](const Vec3& p, bool player) {
        Vec3 rel = p - v.pos;
        float along = dot(rel, f), lat = dot(rel, r);
        if (along > 0 && along < range * 0.7f && std::fabs(lat) < v.spec().width * 0.5f + 0.8f) {
            float d = along - halfL;
            if (d < best) { best = d; isPlayer = player; }
        }
    };
    for (const Ped& p : w.peds)
        if (p.active && p.state != PedState::InVehicle && dist2XZ(p.pos, v.pos) < range * range) checkPed(p.pos, false);
    if (w.player.vehicle < 0) checkPed(w.player.pos, true);
    return best;
}

static void controlSpeed(Vehicle& v, float desired) {
    float sp = v.forwardSpeed();
    float err = desired - sp;
    v.ctl.throttle = clampf(err * 0.5f, 0.f, 1.f);
    v.ctl.brake = err < -0.5f ? clampf(-err * 0.35f, 0.f, 1.f) : 0.f;
    if (desired < 0.3f && sp < 1.f) { v.ctl.throttle = 0; v.ctl.brake = 1.f; }
}

static void steerTowards(Vehicle& v, const Vec3& target) {
    Vec3 local = target - v.pos;
    float ang = std::atan2(dot(local, v.right()), dot(local, v.forward()));
    v.ctl.steer = clampf(ang * 2.2f, -1.f, 1.f);
}

void aiDriveRoad(World& w, Vehicle& v, float dt, float cruise, bool obeySignals, const Vec3* goal) {
    if (v.fromNode < 0 || v.toNode < 0) {
        int n = w.city.nearestNode(v.pos);
        if (n < 0) return;
        v.fromNode = n;
        for (int nb : w.city.nodes[n].nb) if (nb >= 0) { v.toNode = nb; break; }
        if (v.toNode < 0) return;
    }
    const RoadNode& A = w.city.nodes[v.fromNode];
    const RoadNode& B = w.city.nodes[v.toNode];
    Vec3 dir = normalize(B.pos - A.pos);
    Vec3 rt = laneRight(dir);
    float distToB = dot(B.pos - v.pos, dir);
    if (v.nextNode < 0) v.nextNode = chooseNext(w, v, goal);
    Vec3 nd = normalize(w.city.nodes[v.nextNode].pos - B.pos);
    bool uTurn = v.nextNode == v.fromNode;

    Vec3 target;
    if (distToB > 18.f || uTurn) {
        Vec3 onLine = A.pos + dir * dot(v.pos - A.pos, dir);
        target = onLine + dir * 12.f + rt * v.lane;
        if (uTurn && distToB < 14.f) target = B.pos + nd * 8.f + laneRight(nd) * v.lane;
    } else {
        target = B.pos + nd * 10.f + laneRight(nd) * v.lane;
    }
    bool aligned = dot(v.forward(), nd) > 0.8f;
    if ((distToB < 14.f && aligned && dot(v.pos - B.pos, nd) > -v.lane - 2.f) || distToB < -8.f) {
        v.fromNode = v.toNode; v.toNode = v.nextNode; v.nextNode = -1;
    }

    float desired = cruise;
    bool emergencyBehind = false, blockedByPlayer = false;
    float obs = obstacleDistance(w, v, 26.f, blockedByPlayer, emergencyBehind);
    if (obs < 1e8f) desired = std::min(desired, std::max(0.f, (obs - 3.f) * 0.9f));
    if (obeySignals && distToB > 10.5f && distToB < 34.f && !trafficSignalGreen(w, v.toNode, std::fabs(dir.x) > 0.5f))
        desired = std::min(desired, std::max(0.f, (distToB - 13.f) * 0.7f));
    if (distToB < 22.f && dot(dir, nd) < 0.7f) desired = std::min(desired, 7.f);  // slow for turns
    if (emergencyBehind && v.driver == Driver::Traffic) { target = target + rt * 3.f; desired = std::min(desired, 3.f); }
    steerTowards(v, target);
    controlSpeed(v, desired);
    v.ctl.handbrake = false;

    // Honk at a player blocking the lane; recover from being stuck.
    if (desired < 0.5f && blockedByPlayer) {
        v.aiTimer += dt;
        if (v.aiTimer > 2.5f) { w.sound(SoundType::Horn, v.pos, 0.7f); v.aiTimer = -2.f; }
    }
    if (cruise > 2 && desired > 2.f && v.speed() < 0.6f) v.stuckTimer += dt; else v.stuckTimer = std::max(0.f, v.stuckTimer - dt);
    if (v.stuckTimer > 4.f) {
        v.ctl.throttle = 0; v.ctl.brake = 1.f; v.ctl.steer = -v.ctl.steer;
        if (v.stuckTimer > 6.f) v.stuckTimer = 0;
    }
}

void aiSteerTo(World& w, Vehicle& v, const Vec3& target, float desiredSpeed, float dt) {
    (void)dt;
    bool bp, eb;
    float obs = obstacleDistance(w, v, 14.f, bp, eb);
    float desired = desiredSpeed;
    if (obs < 1e8f && !bp) desired = std::min(desired, std::max(2.f, (obs - 2.f) * 1.2f));
    steerTowards(v, target);
    controlSpeed(v, desired);
    Vec3 local = target - v.pos;
    float ang = std::atan2(dot(local, v.right()), dot(local, v.forward()));
    v.ctl.handbrake = std::fabs(ang) > 1.2f && v.speed() > 12.f;
}

void updateTraffic(World& w, float dt) {
    Vec3 pp = w.playerPos();
    bool night = w.env.night() > 0.5f || w.env.rain > 0.4f || w.env.fog > 0.5f;
    int count = 0;
    for (size_t i = 0; i < w.vehicles.size(); i++) {
        Vehicle& v = w.vehicles[i];
        if (!v.active) continue;
        bool isPlayers = (int)i == w.player.vehicle;
        float d = distXZ(v.pos, pp);
        if (!isPlayers && !v.persistent && d > 340.f && v.driver != Driver::Police) { v.active = false; continue; }
        if (!isPlayers && !v.persistent && v.destroyed && d > 120.f) { v.active = false; continue; }
        if (v.driver == Driver::Traffic) {
            count++;
            v.lightsOn = night;
            if (!v.destroyed) aiDriveRoad(w, v, dt, v.desiredSpeed, true, nullptr);
        }
    }
    int maxTraffic = w.settings.maxTraffic;
    if (w.time < 0.5f) maxTraffic = 0;
    int spawnBudget = 2;
    while (count < maxTraffic && spawnBudget-- > 0) {
        int from = w.city.randomRoadNodeNear(pp, 110.f, 260.f, w.rng);
        if (from < 0) break;
        const RoadNode& n = w.city.nodes[from];
        int opts[4], k = 0;
        for (int nb : n.nb) if (nb >= 0) opts[k++] = nb;
        if (!k) continue;
        int to = opts[w.rng.irange(0, k - 1)];
        Vec3 dir = normalize(w.city.nodes[to].pos - n.pos);
        float along = w.rng.range(16.f, 70.f);
        Vec3 pos = n.pos + dir * along;
        bool blocked = false;
        for (const Vehicle& o : w.vehicles)
            if (o.active && dist2XZ(o.pos, pos) < 12.f * 12.f) { blocked = true; break; }
        if (blocked) continue;
        if (w.city.onBridge(pos.x, pos.z) == false && w.city.isWater(pos.x, pos.z)) continue;
        District dist = w.city.districtAt(pos.x, pos.z);
        VehicleClass cls = pickTrafficClass(dist, w.rng, w.env.hours);
        // Cash-in-transit trucks run between banks during business hours.
        if ((dist == District::Downtown || dist == District::OceanStrip) && w.env.hours > 8 && w.env.hours < 18 && w.rng.chance(0.03f)) cls = VehicleClass::Armored;
        int id = w.spawnVehicle(cls, pos, yawFromDir(dir), Driver::Traffic);
        if (id < 0) break;
        Vehicle& v = w.vehicles[id];
        v.lane = (v.cls == VehicleClass::Bus || v.cls == VehicleClass::Truck || w.rng.chance(0.5f)) ? 7.5f : 2.5f;
        placeOnSegment(w, v, from, to, along);
        float speedMul = (dist == District::Residential || dist == District::Suburb) ? 0.85f : 1.f;
        v.desiredSpeed = w.rng.range(11.f, 16.f) * speedMul;
        if (cls == VehicleClass::Bus || cls == VehicleClass::Truck) v.desiredSpeed = 10.f;
        v.vel = v.forward() * v.desiredSpeed * 0.8f;
        count++;
    }
}

}  // namespace tw
