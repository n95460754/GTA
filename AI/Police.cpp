// Police and emergency services: original 5-star heat system with witnesses, line-of-sight
// based search areas, escalating response (patrols -> pursuit -> armed response -> helicopter
// with searchlight -> roadblocks), arrests, crime-scene investigation and ambulances.
#include "AI.h"
#include <algorithm>

namespace tw {

int starsForHeat(float h) { return h >= 16.f ? 5 : h >= 10.f ? 4 : h >= 6.f ? 3 : h >= 3.f ? 2 : h >= 0.9f ? 1 : 0; }

void addHeatDirect(World& w, float heat) {
    Wanted& wd = w.wanted;
    int before = wd.stars;
    wd.heat = std::min(25.f, wd.heat + heat);
    wd.stars = std::max(wd.stars, starsForHeat(wd.heat));
    wd.lastKnown = w.playerPos();
    wd.unseenTime = 0;
    if (wd.stars > before) {
        w.sound(SoundType::Beep, w.playerPos(), 0.6f);
        wd.flash = 2.f;
    }
}

void clearWanted(World& w) {
    w.wanted.heat = 0; w.wanted.stars = 0; w.wanted.unseenTime = 0; w.wanted.searchRadius = 0;
    for (Vehicle& v : w.vehicles)
        if (v.active && v.driver == Driver::Police) { v.sirenOn = false; v.aiMode = 0; }
    for (Ped& p : w.peds)
        if (p.active && p.type == PedType::Police && p.state == PedState::Goto) { p.state = PedState::Walk; p.persistent = false; }
}

static bool playerVisibleFrom(World& w, const Vec3& eye, float range) {
    Vec3 pp = w.playerPos() + Vec3(0, 1.2f, 0);
    if (distXZ(eye, pp) > range) return false;
    if (w.player.inPenthouse) return false;
    return w.col.lineOfSight(eye, pp);
}

static void spawnPoliceCar(World& w, const Vec3& around, bool roadblock) {
    int from = w.city.randomRoadNodeNear(around, roadblock ? 70.f : 150.f, roadblock ? 140.f : 260.f, w.rng);
    if (from < 0) return;
    const RoadNode& n = w.city.nodes[from];
    int to = -1;
    for (int nb : n.nb) if (nb >= 0 && (to < 0 || w.rng.chance(0.5f))) to = nb;
    if (to < 0) return;
    if (roadblock) {
        for (int k = 0; k < 2; k++) {
            Vec3 d = normalize(w.city.nodes[to].pos - n.pos);
            Vec3 pos = n.pos + d * 18.f + Vec3(-d.z, 0, d.x) * (k ? 3.5f : -3.5f);
            int id = w.spawnVehicle(VehicleClass::Police, pos, yawFromDir(Vec3(-d.z, 0, d.x)) + (k ? 0.3f : -0.3f), Driver::Police);
            if (id >= 0) { w.vehicles[id].aiMode = 2; w.vehicles[id].sirenOn = true; w.vehicles[id].parked = true; }
        }
        return;
    }
    Vec3 d = normalize(w.city.nodes[to].pos - n.pos);
    Vec3 pos = n.pos + d * 15.f + Vec3(-d.z, 0, d.x) * 2.5f;
    int id = w.spawnVehicle(VehicleClass::Police, pos, yawFromDir(d), Driver::Police);
    if (id >= 0) {
        Vehicle& v = w.vehicles[id];
        v.fromNode = from; v.toNode = to; v.lane = 2.5f; v.aiMode = 1; v.sirenOn = true;
    }
}

static void policeShoot(World& w, const Vec3& from, float accuracy) {
    Vec3 pp = w.playerPos() + Vec3(0, 1.2f, 0);
    w.sound(SoundType::Gunshot, from, 0.8f);
    Vec3 dir = normalize(pp - from);
    w.emit(from + dir * 0.8f, dir * 2.f, Vec3(4.f, 3.f, 1.2f), 0.06f, 0.25f, true);
    float d = distXZ(from, pp);
    float p = accuracy * clampf(1.2f - d / 50.f, 0.15f, 1.f) * (w.player.vehicle >= 0 ? 0.6f : 1.f);
    if (w.rng.chance(p)) {
        float dmg = 9.f;
        if (Vehicle* pv = w.playerVehicle()) { pv->health -= 25.f; dmg *= 0.4f; }
        if (w.player.armor > 0) { float a = std::min(w.player.armor, dmg); w.player.armor -= a; dmg -= a; }
        w.player.health -= dmg;
    }
}

void updatePolice(World& w, float dt) {
    Wanted& wd = w.wanted;
    Vec3 pp = w.playerPos();
    wd.flash = std::max(0.f, wd.flash - dt);
    wd.evadedToast = std::max(0.f, wd.evadedToast - dt);
    bool alive = w.player.life == LifeState::Alive;

    // ---- Visibility & search ----
    wd.seenNow = false;
    int policeCars = 0;
    for (Vehicle& v : w.vehicles) {
        if (!v.active || v.driver != Driver::Police || v.destroyed) continue;
        if (v.spec().kind == VehicleKind::Heli) {
            if (wd.stars > 0 && distXZ(v.pos, pp) < 150.f && !w.player.inPenthouse) wd.seenNow = true;
            continue;
        }
        policeCars++;
        if (wd.stars > 0 && playerVisibleFrom(w, v.pos + Vec3(0, 1.5f, 0), 95.f)) wd.seenNow = true;
    }
    for (Ped& p : w.peds)
        if (p.active && p.type == PedType::Police && p.alive() && wd.stars > 0 && playerVisibleFrom(w, p.pos + Vec3(0, 1.6f, 0), 70.f)) wd.seenNow = true;

    if (wd.stars > 0) {
        if (wd.seenNow) { wd.lastKnown = pp; wd.unseenTime = 0; }
        else wd.unseenTime += dt;
        wd.searchRadius = 45.f + wd.unseenTime * 7.f + wd.stars * 10.f;
        float needed = 8.f + wd.stars * 5.f;
        if (wd.unseenTime > needed && alive) {
            clearWanted(w);
            w.notify("YOU LOST THE POLICE", 3.f);
            wd.evadedToast = 3.f;
        }
    }

    // ---- Traffic enforcement: red lights and extreme speeding in front of police ----
    static float enforceCooldown = 0;
    enforceCooldown = std::max(0.f, enforceCooldown - dt);
    if (Vehicle* pv = w.playerVehicle()) {
        if (wd.stars == 0 && enforceCooldown <= 0 && pv->spec().kind == VehicleKind::Car) {
            int node = w.city.nearestNode(pv->pos);
            bool violation = false;
            const char* what = nullptr;
            if (node >= 0 && w.city.nodes[node].signal && distXZ(w.city.nodes[node].pos, pv->pos) < 9.f && pv->speed() > 8.f) {
                bool alongX = std::fabs(pv->vel.x) > std::fabs(pv->vel.z);
                if (!trafficSignalGreen(w, node, alongX)) { violation = true; what = "RAN A RED LIGHT"; }
            }
            if (pv->speed() > 38.f) { violation = true; what = "EXCESSIVE SPEED"; }
            if (violation) {
                for (const Vehicle& v : w.vehicles)
                    if (v.active && v.driver == Driver::Police && !v.destroyed && playerVisibleFrom(w, v.pos + Vec3(0, 1.5f, 0), 60.f)) {
                        addHeatDirect(w, 1.0f);
                        w.notify(std::string("TRAFFIC VIOLATION: ") + what, 3.f);
                        enforceCooldown = 15.f;
                        break;
                    }
            }
        }
    }

    // ---- Investigation of unwitnessed violent crimes ----
    if (wd.investigating) {
        wd.investigateTimer -= dt;
        if (wd.investigateTimer <= 0 || wd.stars > 0) wd.investigating = false;
        else if (distXZ(pp, wd.investigatePos) < 40.f) {
            for (const Vehicle& v : w.vehicles)
                if (v.active && v.driver == Driver::Police && v.aiMode == 3 && distXZ(v.pos, wd.investigatePos) < 30.f && playerVisibleFrom(w, v.pos + Vec3(0, 1.5f, 0), 40.f)) {
                    addHeatDirect(w, 1.2f);
                    w.notify("POLICE FOUND YOU NEAR THE CRIME SCENE", 3.f);
                    wd.investigating = false;
                    break;
                }
        }
        if (wd.investigating && policeCars == 0 && w.rng.chance(dt * 0.3f)) {
            spawnPoliceCar(w, wd.investigatePos, false);
            for (Vehicle& v : w.vehicles) if (v.active && v.driver == Driver::Police && v.aiMode == 1) { v.aiMode = 3; v.sirenOn = false; }
        }
    }

    // ---- Dispatch ----
    static const int kCars[6] = {0, 2, 3, 5, 7, 9};
    wd.dispatchTimer -= dt;
    if (wd.stars > 0 && alive && wd.dispatchTimer <= 0 && policeCars < kCars[wd.stars] && !w.player.inPenthouse) {
        spawnPoliceCar(w, wd.seenNow ? pp : wd.lastKnown, false);
        wd.dispatchTimer = 2.5f;
    }
    static float roadblockTimer = 0;
    roadblockTimer -= dt;
    if (wd.stars >= 4 && roadblockTimer <= 0 && w.player.vehicle >= 0) {
        spawnPoliceCar(w, pp + w.vehicles[w.player.vehicle].vel * 6.f, true);
        roadblockTimer = 30.f;
    }
    // Police helicopter from 3 stars.
    if (wd.stars >= 3 && (wd.heliVehicle < 0 || !w.vehicles[wd.heliVehicle].active || w.vehicles[wd.heliVehicle].destroyed)) {
        wd.heliTimer -= dt;
        if (wd.heliTimer <= 0) {
            Vec3 p = pp + Vec3(w.rng.range(-200.f, 200.f), 70.f, w.rng.range(-200.f, 200.f));
            int id = w.spawnVehicle(VehicleClass::Helicopter, p, 0, Driver::Police);
            if (id >= 0) {
                Vehicle& h = w.vehicles[id];
                h.color = Vec3(0.1f, 0.14f, 0.3f); h.rotor = 1.f; h.sirenOn = true; h.aiMode = 1;
                wd.heliVehicle = id;
            }
            wd.heliTimer = 20.f;
        }
    }

    // ---- Police vehicle behaviour ----
    for (size_t i = 0; i < w.vehicles.size(); i++) {
        Vehicle& v = w.vehicles[i];
        if (!v.active || v.driver != Driver::Police) continue;
        if ((int)i == w.player.vehicle) continue;
        float d = distXZ(v.pos, pp);
        if (v.destroyed) { v.ctl = VehicleControls(); continue; }
        if (wd.stars == 0 && v.aiMode != 3 && d > 260.f) { v.active = false; if ((int)i == wd.heliVehicle) wd.heliVehicle = -1; continue; }
        v.lightsOn = w.env.night() > 0.5f || w.env.rain > 0.4f;
        if (v.spec().kind == VehicleKind::Heli) {
            Vec3 target = wd.stars > 0 ? (wd.seenNow ? pp : wd.lastKnown) : v.pos + v.forward() * 100.f + Vec3(0, 0, 0);
            if (wd.stars == 0) { target = v.pos + Vec3(300, 0, 300); }
            float ground = w.city.groundHeight(v.pos.x, v.pos.z);
            float wantAlt = ground + 48.f;
            Vec3 to = target - v.pos; to.y = 0;
            float dist = length(to);
            float ang = std::atan2(dot(to, v.right()), dot(to, v.forward()));
            v.ctl.steer = clampf(ang * 1.5f, -1.f, 1.f);
            v.ctl.throttle = clampf((dist - 25.f) / 60.f, 0.f, 1.f) * (std::fabs(ang) < 0.8f ? 1.f : 0.3f);
            v.ctl.brake = dist < 20.f ? 0.5f : 0.f;
            v.ctl.lift = clampf((wantAlt - v.pos.y) * 0.15f, -1.f, 1.f);
            if (wd.stars >= 4 && dist < 70.f && wd.seenNow) {
                v.aiTimer -= dt;
                if (v.aiTimer <= 0) { policeShoot(w, v.pos + Vec3(0, 0.5f, 0), 0.25f); v.aiTimer = 1.2f; }
            }
            continue;
        }
        if (v.aiMode == 2) {  // roadblock: stay put
            v.ctl = VehicleControls(); v.ctl.brake = 1;
            if (wd.stars == 0) v.aiMode = 0;
            if (wd.stars >= 3 && d < 40.f && wd.seenNow) { v.aiTimer -= dt; if (v.aiTimer <= 0) { policeShoot(w, v.pos + Vec3(0, 1.4f, 0), 0.3f); v.aiTimer = 1.5f; } }
            continue;
        }
        if (v.aiMode == 3) {  // investigating a crime scene
            if (distXZ(v.pos, wd.investigatePos) > 18.f) aiDriveRoad(w, v, dt, 12.f, true, &wd.investigatePos);
            else { v.ctl = VehicleControls(); v.ctl.brake = 1; }
            if (!wd.investigating) v.aiMode = 0;
            continue;
        }
        if (wd.stars > 0 && alive) {
            v.aiMode = 1;
            v.sirenOn = true;
            Vec3 target = wd.seenNow ? pp : wd.lastKnown + Vec3(std::sin(w.time * 0.3f + i) * wd.searchRadius * 0.6f, 0, std::cos(w.time * 0.23f + i) * wd.searchRadius * 0.6f);
            bool los = wd.seenNow && d < 70.f;
            if (los || d < 25.f) {
                float want = w.player.vehicle >= 0 ? clampf(d * 0.8f, 6.f, 36.f) : (d > 12.f ? 14.f : 0.f);
                aiSteerTo(w, v, target, want, dt);
            } else {
                aiDriveRoad(w, v, dt, 26.f, false, &target);
            }
            // Officers get out to make an arrest when the suspect is on foot and close by.
            if (w.player.vehicle < 0 && d < 16.f && v.speed() < 2.f && v.aiTimer <= 0 && wd.stars <= 2) {
                int officer = w.spawnPed(PedType::Police, v.pos + v.right() * 2.f, v.yaw);
                if (officer >= 0) {
                    Ped& o = w.peds[officer];
                    o.state = PedState::Goto; o.persistent = true; o.speed = 4.2f; o.target = pp;
                }
                v.aiTimer = 30.f;
            }
            v.aiTimer -= dt;
            if (wd.stars >= 3 && los && d < 45.f) {
                v.ctl.horn = false;
                static float shootT = 0;
                shootT -= dt;
                if (shootT <= 0) { policeShoot(w, v.pos + Vec3(0, 1.4f, 0), 0.22f); shootT = 0.9f; }
            }
        } else {
            v.sirenOn = false;
            v.aiMode = 0;
            aiDriveRoad(w, v, dt, 12.f, true, nullptr);
        }
    }

    // ---- Officers on foot: arrest or engage ----
    float nearestOfficer = 1e9f;
    for (Ped& p : w.peds) {
        if (!p.active || p.type != PedType::Police || !p.alive()) continue;
        if (wd.stars == 0) { if (p.state == PedState::Goto) { p.state = PedState::Walk; p.persistent = false; } continue; }
        float d = distXZ(p.pos, pp);
        nearestOfficer = std::min(nearestOfficer, d);
        if (p.state != PedState::Goto) { p.state = PedState::Goto; p.persistent = true; p.speed = 4.2f; }
        if (wd.stars >= 3 && d < 22.f && wd.seenNow) {
            p.target = p.pos;
            p.yaw = yawFromDir(pp - p.pos);
            p.shootCooldown -= dt;
            if (p.shootCooldown <= 0) { policeShoot(w, p.pos + Vec3(0, 1.5f, 0), 0.3f); p.shootCooldown = 1.1f; }
        } else {
            p.target = wd.seenNow ? pp : wd.lastKnown;
        }
    }
    if (alive && wd.stars > 0 && wd.stars <= 2 && nearestOfficer < 1.8f) {
        bool slow = w.player.vehicle < 0 ? length(w.player.vel) < 3.f : w.vehicles[w.player.vehicle].speed() < 1.f;
        if (slow) w.player.bustProgress += dt; else w.player.bustProgress = std::max(0.f, w.player.bustProgress - dt);
        if (w.player.bustProgress > 2.0f) {
            w.player.life = LifeState::Busted;
            w.player.lifeTimer = 0;
            w.player.bustProgress = 0;
        }
    } else w.player.bustProgress = std::max(0.f, w.player.bustProgress - dt * 0.5f);

    // ---- Ambulance responds to bodies near the player ----
    int ambulance = -1;
    for (size_t i = 0; i < w.vehicles.size(); i++)
        if (w.vehicles[i].active && w.vehicles[i].driver == Driver::Emergency) ambulance = (int)i;
    if (ambulance < 0) {
        for (Ped& p : w.peds) {
            if (!p.active || p.state != PedState::Dead || p.reportedBody || p.deadTimer < 6.f || distXZ(p.pos, pp) > 160.f) continue;
            int from = w.city.randomRoadNodeNear(p.pos, 120.f, 220.f, w.rng);
            if (from < 0) break;
            int to = -1;
            for (int nb : w.city.nodes[from].nb) if (nb >= 0) to = nb;
            if (to < 0) break;
            int id = w.spawnVehicle(VehicleClass::Ambulance, w.city.nodes[from].pos, 0, Driver::Emergency);
            if (id >= 0) {
                Vehicle& a = w.vehicles[id];
                a.lane = 2.5f;
                placeOnSegment(w, a, from, to, 12.f);
                a.aiTarget = p.pos; a.aiMode = 1; a.sirenOn = true; a.aiTimer = 0;
                p.reportedBody = true;
            }
            break;
        }
    } else {
        Vehicle& a = w.vehicles[ambulance];
        a.lightsOn = w.env.night() > 0.5f;
        if (a.destroyed) a.driver = Driver::None;
        else if (a.aiMode == 1) {
            float d = distXZ(a.pos, a.aiTarget);
            if (d > 16.f) aiDriveRoad(w, a, dt, 18.f, false, &a.aiTarget);
            else {
                a.ctl = VehicleControls(); a.ctl.brake = 1;
                a.aiTimer += dt;
                if (a.aiTimer > 6.f) {
                    for (Ped& p : w.peds) if (p.active && p.state == PedState::Dead && distXZ(p.pos, a.aiTarget) < 20.f) p.active = false;
                    a.aiMode = 2; a.sirenOn = false;
                }
            }
        } else {
            aiDriveRoad(w, a, dt, 14.f, true, nullptr);
            if (distXZ(a.pos, pp) > 250.f) a.active = false;
        }
    }
}

}  // namespace tw
