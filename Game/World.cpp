#include "World.h"

namespace tw {

int World::spawnVehicle(VehicleClass c, const Vec3& pos, float yaw, Driver d) {
    int slot = -1;
    for (size_t i = 0; i < vehicles.size(); i++)
        if (!vehicles[i].active && (int)i != player.vehicle) { slot = (int)i; break; }
    if (slot < 0) {
        if (vehicles.size() >= vehicles.capacity()) return -1;  // never reallocate (indices/pointers stay valid)
        vehicles.emplace_back();
        slot = (int)vehicles.size() - 1;
    }
    Vehicle v;
    v.id = nextId++;
    v.cls = c;
    v.pos = pos;
    v.yaw = yaw;
    v.driver = d;
    v.color = randomCarColor(rng);
    if (c == VehicleClass::Police) v.color = Vec3(0.92f, 0.92f, 0.92f);
    if (c == VehicleClass::Taxi) v.color = Vec3(0.95f, 0.75f, 0.1f);
    if (c == VehicleClass::Ambulance) v.color = Vec3(0.95f, 0.95f, 0.95f);
    if (c == VehicleClass::Helicopter) v.color = Vec3(0.85f, 0.2f, 0.15f);
    v.parked = d == Driver::None;
    vehicles[slot] = v;
    return slot;
}

int World::spawnPed(PedType t, const Vec3& pos, float yaw) {
    int slot = -1;
    for (size_t i = 0; i < peds.size(); i++)
        if (!peds[i].active) { slot = (int)i; break; }
    if (slot < 0) {
        if (peds.size() >= peds.capacity()) return -1;
        peds.emplace_back();
        slot = (int)peds.size() - 1;
    }
    Ped p;
    p.id = nextId++;
    p.type = t;
    p.pos = pos;
    p.yaw = yaw;
    p.look = randomOutfit(t, rng);
    p.anim = rng.range(0, TAU);
    p.target = pos;
    peds[slot] = p;
    return slot;
}

void World::notify(const std::string& s, float t) {
    for (const Notification& n : notes) if (n.text == s && n.timer > 1.f) return;
    notes.push_back({s, t});
    while (notes.size() > 5) notes.pop_front();
}

void World::emit(const Vec3& p, const Vec3& v, const Vec3& c, float life, float size, bool emissive, float gravity) {
    if (headless) return;
    if (particles.size() > 1500) return;
    particles.push_back({p, v, life, life, size, c, emissive, gravity});
}

void World::post(const std::string& handle, const std::string& text) {
    feed.push_back({handle, text, 9.f});
    while (feed.size() > 3) feed.pop_front();
}

void World::dropCash(const Vec3& p, int amount) {
    for (Pickup& k : pickups)
        if (!k.active) { k = {p, amount, 120.f, true}; return; }
    if (pickups.size() < 64) pickups.push_back({p, amount, 120.f, true});
}

void World::addMoney(int amount) {
    player.money += amount;
    if (amount > 0) sound(SoundType::Cash, playerPos(), 0.7f);
}

void World::explosion(const Vec3& p) {
    sound(SoundType::Explosion, p, 1.f);
    for (int i = 0; i < 60; i++) {
        Vec3 d(rng.range(-1, 1), rng.range(0.2f, 1.2f), rng.range(-1, 1));
        emit(p, d * rng.range(4.f, 14.f), i % 3 ? Vec3(4.f, 1.8f, 0.4f) : Vec3(3.f, 3.f, 1.f), rng.range(0.4f, 1.0f), rng.range(0.4f, 1.0f), true, 4.f);
    }
    for (int i = 0; i < 25; i++)
        emit(p + Vec3(rng.range(-1, 1), 0, rng.range(-1, 1)), Vec3(rng.range(-1, 1), rng.range(1.f, 4.f), rng.range(-1, 1)), Vec3(0.12f, 0.12f, 0.12f), rng.range(2.f, 4.f), rng.range(1.2f, 2.2f), false, -0.6f);
    // Damage nearby actors.
    for (Vehicle& v : vehicles) {
        if (!v.active) continue;
        float d = length(v.pos - p);
        if (d < 9.f && d > 0.5f) { v.health -= (9.f - d) * 90.f; v.vel += normalize(v.pos - p) * (9.f - d) * 1.5f; }
    }
    for (Ped& pd : peds) {
        if (!pd.active || !pd.alive()) continue;
        if (length(pd.pos - p) < 7.f) { pd.state = PedState::Dead; pd.health = 0; pd.vel = normalize(pd.pos - p) * 6.f; }
    }
    if (player.vehicle < 0 && length(player.pos - p) < 7.f) player.health -= (7.f - length(player.pos - p)) * 22.f;
}

}  // namespace tw
