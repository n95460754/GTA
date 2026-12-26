// Pedestrians: time-of-day/district dependent population, sidewalk navigation with road
// crossings at signals, conversations, umbrellas in the rain, fleeing/cowering, witnesses that
// phone the police, and vehicle impacts.
#include "AI.h"
#include <algorithm>

namespace tw {

static Vec3 blockCorner(int bx, int bz, int corner) {
    float x0 = bx * City::CELL, z0 = bz * City::CELL, m = City::ROAD_HALF + 2.f, C = City::CELL;
    switch (corner & 3) {
        case 0: return Vec3(x0 + m, City::LAND_Y, z0 + m);
        case 1: return Vec3(x0 + C - m, City::LAND_Y, z0 + m);
        case 2: return Vec3(x0 + C - m, City::LAND_Y, z0 + C - m);
        default: return Vec3(x0 + m, City::LAND_Y, z0 + C - m);
    }
}

static PedType pickPedType(District d, float hour, Rng& rng) {
    bool night = hour >= 20.f || hour < 5.f;
    bool morning = hour >= 6.f && hour < 9.f, evening = hour >= 17.f && hour < 20.f;
    float r = rng.f();
    switch (d) {
        case District::Downtown:
            if (!night && r < 0.55f) return PedType::Worker;
            if (r < 0.7f) return PedType::Tourist;
            break;
        case District::OceanStrip: case District::Beach:
            if (night && r < 0.6f) return PedType::Partygoer;
            if ((morning || evening) && r < 0.25f) return PedType::Jogger;
            if (!night && r < 0.65f) return PedType::Tourist;
            break;
        case District::Port: case District::Industrial:
            if (r < 0.75f) return PedType::Worker;
            break;
        case District::Residential: case District::Suburb:
            if ((morning || evening) && r < 0.3f) return PedType::Jogger;
            break;
        default: break;
    }
    return PedType::Resident;
}

static float populationDensity(const World& w) {
    float h = w.env.hours;
    float d = h < 5 ? 0.35f : h < 7 ? 0.55f : h < 10 ? 0.9f : h < 17 ? 1.0f : h < 21 ? 0.95f : 0.6f;
    d *= 1.f - w.env.rain * 0.35f;
    return d;
}

static void setWalkTarget(Ped& p) { p.target = blockCorner(p.bx, p.bz, p.corner); }

void reportCrime(World& w, const Vec3& where, float heat, bool violent, const char* what) {
    w.player.lastCrimeTime = w.time;
    Vec3 eye = where + Vec3(0, 1.6f, 0);
    // Police who see it react immediately.
    for (const Vehicle& v : w.vehicles) {
        if (!v.active || v.cls != VehicleClass::Police || v.destroyed) continue;
        float d = distXZ(v.pos, where);
        if (d < 70.f && w.col.lineOfSight(v.pos + Vec3(0, 1.5f, 0), eye)) {
            addHeatDirect(w, heat * 1.5f);
            w.wanted.lastKnown = w.playerPos();
            if (what) w.notify(std::string("POLICE WITNESSED: ") + what, 3.f);
            return;
        }
    }
    int witnesses = 0;
    for (Ped& p : w.peds) {
        if (!p.active || !p.alive() || p.state == PedState::InVehicle || p.persistent) continue;
        float d = distXZ(p.pos, where);
        if (p.type == PedType::Police && d < 60.f && w.col.lineOfSight(p.pos + Vec3(0, 1.6f, 0), eye)) {
            addHeatDirect(w, heat * 1.5f);
            w.wanted.lastKnown = w.playerPos();
            return;
        }
        if (d < 55.f && w.col.lineOfSight(p.pos + Vec3(0, 1.6f, 0), eye)) {
            p.crimePos = where;
            p.witnessHeat = std::max(p.witnessHeat, heat);
            if (p.witnessTimer <= 0) p.witnessTimer = w.rng.range(3.f, 7.f);
            witnesses++;
            if (violent || d < 12.f) {
                p.state = d < 15.f && violent && w.rng.chance(0.4f) ? PedState::Cower : PedState::Flee;
                p.fearFrom = where;
                p.stateTimer = w.rng.range(5.f, 10.f);
                if (w.rng.chance(0.3f)) { p.line = 1000 + w.rng.irange(0, pedShoutCount() - 1); p.lineTimer = 2.5f; }
            }
        }
    }
    if (witnesses == 0) {
        // Nobody saw it, but violent crimes leave evidence: police may investigate the scene.
        if (violent && !w.wanted.investigating) {
            w.wanted.investigating = true;
            w.wanted.investigatePos = where;
            w.wanted.investigateTimer = 45.f;
        }
    }
}

void updatePedestrians(World& w, float dt) {
    Vec3 pp = w.playerPos();
    int alive = 0;
    float rainNow = w.env.rain;
    for (size_t i = 0; i < w.peds.size(); i++) {
        Ped& p = w.peds[i];
        if (!p.active) continue;
        float dPlayer = distXZ(p.pos, pp);
        if (!p.persistent && (dPlayer > 170.f || (p.state == PedState::Dead && p.deadTimer > 60.f && dPlayer > 40.f))) { p.active = false; continue; }
        if (p.state == PedState::InVehicle) continue;
        alive++;
        p.lineTimer -= dt;
        if (p.lineTimer <= 0) p.line = -1;
        p.stateTimer -= dt;

        // Witness phone call.
        if (p.witnessTimer > 0 && p.alive()) {
            p.witnessTimer -= dt;
            if (p.witnessTimer <= 0 && p.witnessHeat > 0) {
                addHeatDirect(w, p.witnessHeat);
                w.wanted.lastKnown = p.crimePos;
                if (w.wanted.stars > 0) w.notify("A WITNESS CALLED THE POLICE", 2.5f);
                p.witnessHeat = 0;
            }
        }

        // Vehicle impacts and near misses.
        if (p.alive() && p.state != PedState::Knocked) {
            for (size_t vi = 0; vi < w.vehicles.size(); vi++) {
                Vehicle& v = w.vehicles[vi];
                if (!v.active || v.spec().kind == VehicleKind::Heli || v.spec().kind == VehicleKind::Boat) continue;
                if (dist2XZ(v.pos, p.pos) > 64.f) continue;
                float sp = v.speed();
                Vec3 cs[4]; float rad;
                int n = vehicleCircles(v, cs, rad);
                bool hit = false;
                for (int k = 0; k < n; k++) if (dist2XZ(cs[k], p.pos) < (rad + 0.35f) * (rad + 0.35f)) hit = true;
                bool byPlayer = (int)vi == w.player.vehicle;
                if (hit && sp > 2.5f) {
                    p.health -= sp * sp * 1.2f;
                    p.vel = v.vel * 0.8f + Vec3(0, 0, 0);
                    w.sound(SoundType::Scream, p.pos, 0.8f);
                    if (p.health <= 0 || sp > 11.f) { p.state = PedState::Dead; p.health = 0; p.deadTimer = 0; }
                    else { p.state = PedState::Knocked; p.stateTimer = 2.5f; }
                    if (byPlayer) reportCrime(w, p.pos, p.state == PedState::Dead ? (p.type == PedType::Police ? 6.f : 2.5f) : 1.0f, true, p.state == PedState::Dead ? "VEHICULAR HOMICIDE" : "HIT A PEDESTRIAN");
                    break;
                } else if (hit) {
                    p.pos += normalize(p.pos - v.pos) * 0.3f;
                } else if (byPlayer && sp > 9.f && dist2XZ(v.pos, p.pos) < 25.f && p.state != PedState::Flee) {
                    p.state = PedState::Flee; p.fearFrom = v.pos; p.stateTimer = 3.f;
                    p.pos += v.right() * (dot(p.pos - v.pos, v.right()) > 0 ? 1.2f : -1.2f);
                    p.line = 1000 + w.rng.irange(0, 2); p.lineTimer = 2.f;
                }
            }
        }

        // Gunfire nearby: flee or cower.
        if (p.alive() && w.time - w.player.lastShotTime < 0.1f && dPlayer < 45.f && p.type != PedType::Police && p.state != PedState::Knocked) {
            p.state = dPlayer < 12.f && w.rng.chance(0.5f) ? PedState::Cower : PedState::Flee;
            p.fearFrom = pp;
            p.stateTimer = w.rng.range(5.f, 9.f);
        }

        float moveSpeed = 0;
        switch (p.state) {
            case PedState::Walk: {
                Vec3 to = p.target - p.pos; to.y = 0;
                float d = length(to);
                if (d < 0.6f) {
                    // At a corner: maybe cross to the neighbouring block, otherwise continue around.
                    int c = p.corner;
                    bool cross = w.rng.chance(0.3f);
                    if (cross) {
                        int nbx = p.bx, nbz = p.bz, nc = c;
                        bool alongXRoad;  // the road being crossed runs along X?
                        if (w.rng.chance(0.5f)) {  // cross east/west
                            if (c == 1 || c == 2) { nbx++; nc = c == 1 ? 0 : 3; } else { nbx--; nc = c == 0 ? 1 : 2; }
                            alongXRoad = false;
                        } else {
                            if (c == 2 || c == 3) { nbz++; nc = c == 2 ? 1 : 0; } else { nbz--; nc = c == 1 ? 2 : 3; }
                            alongXRoad = true;
                        }
                        int ni = (c == 1 || c == 2) ? p.bx + 1 : p.bx, nj = (c == 2 || c == 3) ? p.bz + 1 : p.bz;
                        int node = w.city.nodeIndex(std::max(0, std::min(City::G, ni)), std::max(0, std::min(City::G, nj)));
                        bool ok = w.city.landCell(nbx, nbz) && w.city.district(nbx, nbz) != District::Airport;
                        if (ok && !trafficSignalGreen(w, node, alongXRoad)) {
                            p.bx = nbx; p.bz = nbz; p.corner = nc;
                            setWalkTarget(p);
                            break;
                        }
                    }
                    p.corner = (p.corner + p.dir + 4) & 3;
                    setWalkTarget(p);
                    if (w.rng.chance(0.12f)) { p.state = PedState::Idle; p.stateTimer = w.rng.range(2.f, 6.f); }
                } else {
                    moveSpeed = p.speed * (rainNow > 0.3f && !p.umbrella ? 1.35f : 1.f);
                    p.yaw = yawFromDir(to);
                    p.pos += to / d * std::min(d, moveSpeed * dt);
                }
                // Strike up a conversation with someone nearby.
                if (p.type != PedType::Jogger && w.rng.chance(dt * 0.05f)) {
                    for (size_t j = 0; j < w.peds.size(); j++) {
                        Ped& o = w.peds[j];
                        if (j == i || !o.active || o.state != PedState::Walk || o.type == PedType::Jogger) continue;
                        if (dist2XZ(o.pos, p.pos) < 9.f) {
                            float t = w.rng.range(6.f, 12.f);
                            p.state = o.state = PedState::Chat;
                            p.stateTimer = o.stateTimer = t;
                            p.partner = (int)j; o.partner = (int)i;
                            p.line = w.rng.irange(0, pedChatLineCount() - 1); p.lineTimer = 4.f;
                            break;
                        }
                    }
                }
            } break;
            case PedState::Idle:
                if (p.stateTimer <= 0 && p.type != PedType::Shopkeeper) p.state = PedState::Walk;
                if (p.type == PedType::Shopkeeper) p.yaw = yawFromDir(pp - p.pos);
                break;
            case PedState::Chat: {
                if (p.partner >= 0 && p.partner < (int)w.peds.size() && w.peds[p.partner].active) {
                    Ped& o = w.peds[p.partner];
                    p.yaw = yawFromDir(o.pos - p.pos);
                    if (p.line < 0 && o.line < 0 && w.rng.chance(dt * 0.6f)) { p.line = w.rng.irange(0, pedChatLineCount() - 1); p.lineTimer = 3.5f; }
                    if (o.state != PedState::Chat) p.stateTimer = 0;
                }
                if (p.stateTimer <= 0) { p.state = PedState::Walk; p.partner = -1; }
            } break;
            case PedState::Flee: {
                Vec3 away = p.pos - p.fearFrom; away.y = 0;
                if (length2(away) < 0.01f) away = Vec3(1, 0, 0);
                away = normalize(away);
                moveSpeed = 4.8f;
                p.yaw = yawFromDir(away);
                p.pos += away * moveSpeed * dt;
                if (p.stateTimer <= 0) {
                    p.state = PedState::Walk;
                    p.bx = (int)std::floor(p.pos.x / City::CELL); p.bz = (int)std::floor(p.pos.z / City::CELL);
                    p.corner = w.rng.irange(0, 3);
                    setWalkTarget(p);
                }
            } break;
            case PedState::Cower:
                if (p.stateTimer <= 0) { p.state = PedState::Flee; p.stateTimer = 5.f; }
                break;
            case PedState::Knocked:
                p.pos += p.vel * dt;
                p.vel = p.vel * std::exp(-dt * 4.f);
                if (p.stateTimer <= 0) { p.state = PedState::Flee; p.fearFrom = pp; p.stateTimer = 6.f; }
                break;
            case PedState::Dead:
                p.deadTimer += dt;
                p.pos += p.vel * dt;
                p.vel = p.vel * std::exp(-dt * 5.f);
                break;
            case PedState::Goto: {
                Vec3 to = p.target - p.pos; to.y = 0;
                float d = length(to);
                if (d > 1.0f) { moveSpeed = p.speed; p.yaw = yawFromDir(to); p.pos += to / d * std::min(d, moveSpeed * dt); }
            } break;
            default: break;
        }
        // Keep out of buildings (cheap: only for moving peds).
        if (moveSpeed > 0 || p.state == PedState::Knocked) {
            Vec3 np = p.pos;
            w.col.pushCircle(np, 0.35f, p.pos.y + 0.2f, p.pos.y + 1.8f);
            p.pos.x = np.x; p.pos.z = np.z;
        }
        float lvl;
        if (w.city.isWater(p.pos.x, p.pos.z, &lvl)) {
            p.pos.y = lvl - 0.2f;
            if (p.state == PedState::Walk) { p.corner = (p.corner + 2) & 3; setWalkTarget(p); }
        } else p.pos.y = w.city.groundHeight(p.pos.x, p.pos.z);
        p.anim += dt * moveSpeed * 3.2f;
        if (rainNow > 0.35f && !p.umbrella && p.type != PedType::Jogger && p.type != PedType::Police && w.rng.chance(dt * 0.05f)) p.umbrella = true;
        if (rainNow < 0.1f && p.umbrella && w.rng.chance(dt * 0.1f)) p.umbrella = false;
    }

    // Spawn around the player.
    int target = (int)(w.settings.maxPeds * populationDensity(w));
    if (w.player.inPenthouse) target = 0;
    int budget = 3;
    while (alive < target && budget-- > 0) {
        float a = w.rng.range(0, TAU), r = w.rng.range(35.f, 130.f);
        Vec3 p = pp + Vec3(std::sin(a) * r, 0, std::cos(a) * r);
        int bx = (int)std::floor(p.x / City::CELL), bz = (int)std::floor(p.z / City::CELL);
        if (!w.city.landCell(bx, bz)) continue;
        District d = w.city.district(bx, bz);
        if (d == District::Airport || ((d == District::Swamp || d == District::Forest) && w.rng.chance(0.8f))) continue;
        int corner = w.rng.irange(0, 3);
        Vec3 c0 = blockCorner(bx, bz, corner), c1 = blockCorner(bx, bz, corner + 1);
        Vec3 pos = lerp(c0, c1, w.rng.f());
        if (distXZ(pos, pp) < 30.f) continue;
        PedType t = pickPedType(d, w.env.hours, w.rng);
        int id = w.spawnPed(t, pos, 0);
        if (id < 0) break;
        Ped& np = w.peds[id];
        np.bx = bx; np.bz = bz;
        np.dir = w.rng.chance(0.5f) ? 1 : -1;
        np.corner = np.dir > 0 ? (corner + 1) & 3 : corner;
        setWalkTarget(np);
        np.speed = t == PedType::Jogger ? 3.4f : t == PedType::Worker ? 1.55f : t == PedType::Tourist ? 1.1f : 1.35f;
        np.umbrella = rainNow > 0.35f && t != PedType::Jogger && w.rng.chance(0.6f);
        alive++;
    }

    // Shopkeepers stand at shop entrances near the player.
    for (size_t k = 0; k < w.city.pois.size(); k++) {
        const POI& poi = w.city.pois[k];
        if (poi.type != POIType::ClothingStore && poi.type != POIType::Restaurant && poi.type != POIType::GunShop && poi.type != POIType::Diner && poi.type != POIType::GasStation) continue;
        if (distXZ(poi.pos, pp) > 110.f) continue;
        bool has = false;
        for (const Ped& p : w.peds) if (p.active && p.type == PedType::Shopkeeper && p.partner == -100 - (int)k) { has = true; break; }
        if (has) continue;
        int id = w.spawnPed(PedType::Shopkeeper, poi.pos + Vec3(1.8f, 0, 2.f), -PI * 0.5f);
        if (id >= 0) { w.peds[id].state = PedState::Idle; w.peds[id].stateTimer = 1e9f; w.peds[id].partner = -100 - (int)k; }
    }
}

}  // namespace tw
