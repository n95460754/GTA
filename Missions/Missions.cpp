#include "Missions.h"
#include "../Game/World.h"
#include <queue>
#include <algorithm>
#include <cstdio>

namespace tw {

// Shortest path over the road graph (BFS), returned as node positions.
static std::vector<Vec3> roadRoute(const City& c, const Vec3& from, const Vec3& to, int stride) {
    int a = c.nearestNode(from), b = c.nearestNode(to);
    std::vector<Vec3> out;
    if (a < 0 || b < 0) return out;
    std::vector<int> prev(c.nodes.size(), -2);
    std::queue<int> q;
    q.push(a); prev[a] = -1;
    while (!q.empty()) {
        int n = q.front(); q.pop();
        if (n == b) break;
        for (int nb : c.nodes[n].nb)
            if (nb >= 0 && prev[nb] == -2) { prev[nb] = n; q.push(nb); }
    }
    if (prev[b] == -2) return out;
    std::vector<int> path;
    for (int n = b; n >= 0; n = prev[n]) path.push_back(n);
    std::reverse(path.begin(), path.end());
    for (size_t i = 1; i < path.size(); i++)
        if (i % stride == 0 || i + 1 == path.size()) out.push_back(c.nodes[path[i]].pos);
    return out;
}

void MissionSystem::build(const City& city) {
    defs.clear();
    const POI* diner = city.findPOI(POIType::Diner);
    const POI* garage = city.findPOI(POIType::Garage);
    const POI* club = city.findPOI(POIType::Nightclub);
    const POI* taco = city.findPOI(POIType::Restaurant);
    const POI* marina = city.findPOI(POIType::Marina);
    const POI* heli = city.findPOI(POIType::Helipad);
    if (!diner || !garage || !club || !taco || !marina) return;

    // Find a port node near the waterfront and an industrial node.
    Vec3 portPos(2200, 0, 2500), industrialPos(1100, 0, 2450);
    int pn = city.nearestNode(portPos), in = city.nearestNode(industrialPos);
    if (pn >= 0) portPos = city.nodes[pn].pos;
    if (in >= 0) industrialPos = city.nodes[in].pos;
    Vec3 roadOff(-2.5f, 0, 0);

    {   // 0. Homecoming
        MissionDef m; m.id = "homecoming"; m.title = "HOMECOMING"; m.giver = "MARISOL"; m.start = diner->pos; m.reward = 500;
        Objective t; t.type = ObjType::Talk;
        t.lines = {"MARISOL: CAL REYES. FIVE YEARS AND NOT ONE POSTCARD.", "CAL: I'M HERE NOW. THAT HAS TO COUNT FOR SOMETHING.",
                   "MARISOL: DEX HAS WORK FOR YOU. TAKE MY COUPE - AND BRING IT BACK IN ONE PIECE.",
                   "MARISOL: HIS GARAGE IS IN PALMETTO HEIGHTS. FOLLOW THE YELLOW MARKER."};
        m.objs.push_back(t);
        Objective e; e.type = ObjType::EnterVehicle; e.text = "GET IN MARISOL'S COUPE"; e.spawnVehicle = true; e.vclass = VehicleClass::Muscle;
        e.spawnPos = diner->spawnPos; e.spawnYaw = 0; m.objs.push_back(e);
        Objective d; d.type = ObjType::DriveTo; d.text = "DRIVE TO DEX'S GARAGE"; d.pos = garage->spawnPos; d.radius = 8; d.requireMissionVehicle = true;
        m.objs.push_back(d);
        Objective t2; t2.type = ObjType::Talk;
        t2.lines = {"DEX: SO THE PRODIGAL DRIVER RETURNS. NICE PAINT.", "DEX: COME BY WHEN YOU WANT REAL WORK. AND REPAIRS ARE CHEAP HERE."};
        m.objs.push_back(t2);
        defs.push_back(m);
    }
    {   // 1. Shakedown Run
        MissionDef m; m.id = "shakedown"; m.title = "SHAKEDOWN RUN"; m.giver = "DEX"; m.start = garage->pos; m.reward = 800; m.prereq = 0;
        Objective t; t.type = ObjType::Talk;
        t.lines = {"DEX: A BUYER WANTS PROOF THIS ENGINE HOLDS UP. HIT EVERY CHECKPOINT.", "DEX: DOWN TO THE STRIP AND BACK. DON'T SCRATCH IT."};
        m.objs.push_back(t);
        Objective e; e.type = ObjType::EnterVehicle; e.text = "GET IN THE TEST CAR"; e.spawnVehicle = true; e.vclass = VehicleClass::Sports;
        e.spawnPos = garage->spawnPos; e.spawnYaw = 0; m.objs.push_back(e);
        Objective c; c.type = ObjType::Checkpoints; c.text = "HIT THE CHECKPOINTS"; c.timeLimit = 150; c.requireMissionVehicle = true; c.radius = 11;
        c.checkpoints = roadRoute(city, garage->spawnPos, diner->spawnPos, 2);
        auto back = roadRoute(city, diner->spawnPos, garage->spawnPos, 2);
        c.checkpoints.insert(c.checkpoints.end(), back.begin(), back.end());
        m.objs.push_back(c);
        defs.push_back(m);
    }
    {   // 2. Hot Cargo
        MissionDef m; m.id = "hotcargo"; m.title = "HOT CARGO"; m.giver = "MARISOL"; m.start = diner->pos; m.reward = 1500; m.prereq = 1;
        Objective t; t.type = ObjType::Talk;
        t.lines = {"MARISOL: A FRIEND'S VAN IS SITTING IN PORT RAVELLO. CUSTOMS GOT CURIOUS.",
                   "MARISOL: GET IT OUT, SHAKE ANY TAIL, AND PARK IT AT THE IRONSIDE WAREHOUSE."};
        m.objs.push_back(t);
        Objective g; g.type = ObjType::GoTo; g.text = "GO TO PORT RAVELLO"; g.pos = portPos; g.radius = 25; m.objs.push_back(g);
        Objective e; e.type = ObjType::EnterVehicle; e.text = "STEAL THE VAN"; e.spawnVehicle = true; e.vclass = VehicleClass::Van;
        e.spawnPos = portPos + Vec3(2.5f, 0, 6); e.spawnYaw = 0; m.objs.push_back(e);
        Objective w; w.type = ObjType::GetWanted; w.text = "PORT SECURITY SPOTTED YOU"; w.stars = 2; m.objs.push_back(w);
        Objective l; l.type = ObjType::LoseWanted; l.text = "LOSE THE COPS"; m.objs.push_back(l);
        Objective d; d.type = ObjType::DriveTo; d.text = "DELIVER THE VAN TO IRONSIDE"; d.pos = industrialPos; d.radius = 10; d.requireMissionVehicle = true;
        m.objs.push_back(d);
        defs.push_back(m);
    }
    {   // 3. Neon Nights
        MissionDef m; m.id = "neon"; m.title = "NEON NIGHTS"; m.giver = "VIVIAN"; m.start = club->pos; m.reward = 2000; m.prereq = 2; m.nightOnly = true;
        Objective t; t.type = ObjType::Talk;
        t.lines = {"VIVIAN: YOU MUST BE CAL. MARISOL SAYS YOU DRIVE LIKE THE CITY OWES YOU MONEY.",
                   "VIVIAN: THERE'S A STREET RACE ON THE STRIP TONIGHT. WIN IT AND THE CLUB IS YOURS TO PARK AT."};
        m.objs.push_back(t);
        Objective e; e.type = ObjType::EnterVehicle; e.text = "GET IN VIVIAN'S CAR"; e.spawnVehicle = true; e.vclass = VehicleClass::Sports;
        e.spawnPos = club->spawnPos; e.spawnYaw = 0; m.objs.push_back(e);
        Objective c; c.type = ObjType::Checkpoints; c.text = "WIN THE STREET RACE"; c.timeLimit = 110; c.requireMissionVehicle = true; c.radius = 11;
        c.checkpoints = roadRoute(city, club->spawnPos, taco->spawnPos, 1);
        m.objs.push_back(c);
        defs.push_back(m);
    }
    {   // 4. Island Run
        MissionDef m; m.id = "island"; m.title = "ISLAND RUN"; m.giver = "MARISOL"; m.start = diner->pos; m.reward = 3500; m.prereq = 3;
        Objective t; t.type = ObjType::Talk;
        t.lines = {"MARISOL: LAST FAVOR, I PROMISE. A BOAT IS WAITING AT KEYSTONE MARINA.",
                   "MARISOL: CROSS THE CAUSEWAY, TAKE THE BOAT, BRING IT TO THE PORT BEFORE THE TIDE TURNS."};
        m.objs.push_back(t);
        Objective g; g.type = ObjType::GoTo; g.text = "CROSS THE CAUSEWAY TO KEYSTONE MARINA"; g.pos = marina->pos; g.radius = 12; m.objs.push_back(g);
        Objective e; e.type = ObjType::EnterVehicle; e.text = "BOARD THE SPEEDBOAT"; e.spawnVehicle = true; e.vclass = VehicleClass::Boat;
        e.spawnPos = marina->spawnPos; e.spawnYaw = marina->spawnYaw; m.objs.push_back(e);
        Objective b; b.type = ObjType::BoatTo; b.text = "SAIL TO PORT RAVELLO"; b.pos = Vec3(City::WORLD - 150.f, City::WATER_Y, 2550); b.radius = 30; b.timeLimit = 240;
        b.requireMissionVehicle = true; m.objs.push_back(b);
        Objective t2; t2.type = ObjType::Talk;
        t2.lines = {"MARISOL: YOU DID IT. WELCOME HOME, CAL.", "THANKS FOR PLAYING THE NEXT GEN OPEN WORLD PROTOTYPE."};
        m.objs.push_back(t2);
        defs.push_back(m);
    }
    if (heli) {  // 5. Runway Sprint (repeatable side activity)
        MissionDef m; m.id = "sprint"; m.title = "RUNWAY SPRINT"; m.giver = "SIDE ACTIVITY"; m.start = heli->pos + Vec3(0, 0, 30); m.reward = 250; m.repeatable = true;
        Objective e; e.type = ObjType::EnterVehicle; e.text = "GET IN THE SPRINT CAR"; e.spawnVehicle = true; e.vclass = VehicleClass::Sports;
        e.spawnPos = Vec3(180, City::ROAD_Y + 0.06f, 350); e.spawnYaw = PI * 0.5f; m.objs.push_back(e);
        Objective c; c.type = ObjType::Checkpoints; c.text = "SPRINT DOWN THE RUNWAY AND BACK"; c.timeLimit = 60; c.requireMissionVehicle = true; c.radius = 14;
        c.checkpoints = {Vec3(450, 0.2f, 350), Vec3(720, 0.2f, 350), Vec3(450, 0.2f, 345), Vec3(190, 0.2f, 350)};
        m.objs.push_back(c);
        defs.push_back(m);
    }
    completed.assign(defs.size(), false);
}

bool MissionSystem::available(int i, const World& w) const {
    if (i < 0 || i >= (int)defs.size()) return false;
    const MissionDef& m = defs[i];
    if (completed[i] && !m.repeatable) return false;
    if (m.prereq >= 0 && !completed[m.prereq]) return false;
    if (m.nightOnly && !(w.env.hours >= 19.5f || w.env.hours < 5.f)) return false;
    return true;
}

int MissionSystem::storyCompleted() const {
    int n = 0;
    for (size_t i = 0; i < defs.size(); i++) if (completed[i] && !defs[i].repeatable) n++;
    return n;
}

bool MissionSystem::hasTarget(Vec3& out, float& radius) const {
    if (taxiActive) { out = taxiStage == 0 ? taxiPickup : taxiDrop; radius = 8; return true; }
    if (active < 0) return false;
    const Objective& o = defs[active].objs[step];
    switch (o.type) {
        case ObjType::GoTo: case ObjType::DriveTo: case ObjType::BoatTo: out = o.pos; radius = o.radius; return true;
        case ObjType::Checkpoints: if (checkpoint < (int)o.checkpoints.size()) { out = o.checkpoints[checkpoint]; radius = o.radius; return true; } return false;
        default: return false;
    }
}

void MissionSystem::startMission(World& w, int i) {
    active = i; step = 0; timer = 0; missionVehicle = -1;
    w.big(defs[i].title, Vec3(1.0f, 0.78f, 0.25f), 3.f);
    w.sound(SoundType::Beep, w.playerPos(), 0.8f);
    beginStep(w);
}

void MissionSystem::beginStep(World& w) {
    if (active < 0) return;
    MissionDef& m = defs[active];
    if (step >= (int)m.objs.size()) { pass(w); return; }
    Objective& o = m.objs[step];
    stepTime = 0; checkpoint = 0; lineIndex = 0; lineTimer = 0;
    objectiveText = o.text;
    if (o.timeLimit > 0) timer = o.timeLimit;
    if (o.type == ObjType::EnterVehicle && o.spawnVehicle) {
        Vec3 p = o.spawnPos;
        p.y = w.city.groundHeight(p.x, p.z);
        missionVehicle = w.spawnVehicle(o.vclass, p, o.spawnYaw, Driver::None);
        if (missionVehicle >= 0) {
            Vehicle& v = w.vehicles[missionVehicle];
            v.persistent = true;
            v.parked = true;
            if (o.vclass == VehicleClass::Muscle) v.color = Vec3(0.55f, 0.08f, 0.12f);
            if (o.vclass == VehicleClass::Sports && m.id == "neon") v.color = Vec3(0.75f, 0.2f, 0.9f);
        }
    }
    if (o.type == ObjType::GetWanted) addHeatDirect(w, o.stars == 1 ? 1.5f : o.stars == 2 ? 4.f : 8.f);
    if (o.type == ObjType::Talk && !o.lines.empty()) { w.say(o.lines[0], 4.0f); lineTimer = 4.0f; }
}

void MissionSystem::pass(World& w) {
    if (active < 0) return;
    MissionDef& m = defs[active];
    completed[active] = true;
    w.addMoney(m.reward);
    w.big("MISSION PASSED", Vec3(1.0f, 0.78f, 0.25f), 4.f);
    w.notify("+$" + std::to_string(m.reward) + "  " + m.title);
    w.sound(SoundType::MissionPass, w.playerPos(), 1.f);
    if (m.id == "sprint") {
        float t = defs[active].objs.back().timeLimit - timer;
        if (bestSprint == 0 || t < bestSprint) { bestSprint = t; w.notify("NEW SPRINT RECORD!"); }
    }
    if (missionVehicle >= 0 && missionVehicle < (int)w.vehicles.size()) w.vehicles[missionVehicle].persistent = false;
    active = -1; missionVehicle = -1; objectiveText.clear();
}

void MissionSystem::fail(World& w, const std::string& reason) {
    if (active < 0) return;
    w.big("MISSION FAILED", Vec3(0.95f, 0.25f, 0.25f), 4.f);
    w.notify(reason);
    w.sound(SoundType::MissionFail, w.playerPos(), 1.f);
    if (missionVehicle >= 0 && missionVehicle < (int)w.vehicles.size()) w.vehicles[missionVehicle].persistent = false;
    active = -1; missionVehicle = -1; objectiveText.clear();
}

void MissionSystem::abort(World& w) {
    if (missionVehicle >= 0 && missionVehicle < (int)w.vehicles.size()) w.vehicles[missionVehicle].persistent = false;
    active = -1; missionVehicle = -1; objectiveText.clear();
}

void MissionSystem::update(World& w, float dt, bool interact, bool taxiToggle) {
    updateTaxi(w, dt, taxiToggle);
    Vec3 pp = w.playerPos();
    if (active < 0) {
        if (w.player.vehicle >= 0 || w.player.life != LifeState::Alive || taxiActive) return;
        for (int i = 0; i < (int)defs.size(); i++) {
            if (!available(i, w)) continue;
            if (distXZ(pp, defs[i].start) < 3.0f) {
                w.help("PRESS E TO START: " + defs[i].title + " (" + defs[i].giver + ")");
                if (interact) { startMission(w, i); return; }
            }
        }
        return;
    }
    if (w.player.life != LifeState::Alive) { fail(w, w.player.life == LifeState::Dead ? "YOU WERE TAKEN DOWN." : "YOU WERE ARRESTED."); return; }
    MissionDef& m = defs[active];
    Objective& o = m.objs[step];
    stepTime += dt;
    if (missionVehicle >= 0) {
        Vehicle& mv = w.vehicles[missionVehicle];
        if (!mv.active || mv.destroyed || mv.sinking) { fail(w, "THE VEHICLE WAS DESTROYED."); return; }
    }
    if (o.timeLimit > 0) {
        timer -= dt;
        if (timer <= 0) { fail(w, "OUT OF TIME."); return; }
    }
    bool inMissionVeh = missionVehicle >= 0 && w.player.vehicle == missionVehicle;
    bool done = false;
    switch (o.type) {
        case ObjType::Talk:
            lineTimer -= dt;
            if (lineTimer <= 0 || interact) {
                lineIndex++;
                if (lineIndex >= (int)o.lines.size()) done = true;
                else { w.say(o.lines[lineIndex], 4.0f); lineTimer = 4.0f; }
            }
            break;
        case ObjType::GoTo:
            done = distXZ(pp, o.pos) < o.radius;
            break;
        case ObjType::EnterVehicle:
            done = missionVehicle >= 0 ? inMissionVeh : w.player.vehicle >= 0;
            break;
        case ObjType::DriveTo:
        case ObjType::BoatTo: {
            bool vehOk = o.requireMissionVehicle ? inMissionVeh : w.player.vehicle >= 0;
            if (!vehOk && missionVehicle >= 0 && w.player.vehicle != missionVehicle) objectiveText = "GET BACK IN THE VEHICLE";
            else objectiveText = o.text;
            Vehicle* pv = w.playerVehicle();
            done = vehOk && distXZ(pp, o.pos) < o.radius && pv && pv->speed() < 9.f;
            if (o.type == ObjType::DriveTo && done && w.wanted.stars > 0) { done = false; objectiveText = "LOSE THE COPS FIRST"; }
        } break;
        case ObjType::Checkpoints: {
            bool vehOk = o.requireMissionVehicle ? inMissionVeh : w.player.vehicle >= 0;
            objectiveText = vehOk ? o.text + "  " + std::to_string(checkpoint) + "/" + std::to_string(o.checkpoints.size()) : "GET BACK IN THE VEHICLE";
            if (vehOk && checkpoint < (int)o.checkpoints.size() && distXZ(pp, o.checkpoints[checkpoint]) < o.radius) {
                checkpoint++;
                w.sound(SoundType::Beep, pp, 0.7f);
            }
            done = checkpoint >= (int)o.checkpoints.size();
        } break;
        case ObjType::LoseWanted:
            done = w.wanted.stars == 0;
            break;
        case ObjType::GetWanted:
            done = stepTime > 1.0f;
            break;
    }
    if (done) { step++; beginStep(w); }
}

void MissionSystem::updateTaxi(World& w, float dt, bool toggle) {
    Vehicle* v = w.playerVehicle();
    bool inTaxi = v && v->cls == VehicleClass::Taxi;
    if (toggle && inTaxi && active < 0) {
        taxiActive = !taxiActive;
        taxiStage = 0;
        if (taxiActive) w.notify("TAXI DUTY STARTED. PICK UP FARES.");
        else w.notify("TAXI DUTY ENDED. FARES: " + std::to_string(taxiFares));
        if (taxiActive) {
            int n = w.city.randomRoadNodeNear(v->pos, 150, 380, w.rng);
            taxiPickup = n >= 0 ? w.city.nodes[n].pos + Vec3(14, 0, 14) : v->pos + Vec3(100, 0, 0);
            taxiPickup.y = City::LAND_Y;
            taxiPed = w.spawnPed(PedType::Tourist, taxiPickup, 0);
            if (taxiPed >= 0) { w.peds[taxiPed].persistent = true; w.peds[taxiPed].state = PedState::Idle; w.peds[taxiPed].stateTimer = 1e9f; }
            taxiTimer = 0;
        }
    }
    if (!taxiActive) return;
    if (!inTaxi) { taxiActive = false; w.notify("TAXI DUTY ENDED."); if (taxiPed >= 0) w.peds[taxiPed].persistent = false; return; }
    taxiTimer += dt;
    if (taxiStage == 0) {
        if (distXZ(v->pos, taxiPickup) < 12.f && v->speed() < 3.f) {
            if (taxiPed >= 0) { w.peds[taxiPed].active = false; taxiPed = -1; }
            int n = w.city.randomRoadNodeNear(v->pos, 300, 900, w.rng);
            taxiDrop = n >= 0 ? w.city.nodes[n].pos : v->pos + Vec3(300, 0, 0);
            taxiStage = 1; taxiTimer = 0;
            w.say("FARE: TAKE ME THERE, AND STEP ON IT!", 3.f);
            w.sound(SoundType::Door, v->pos, 0.6f);
        }
    } else {
        if (distXZ(v->pos, taxiDrop) < 12.f && v->speed() < 3.f) {
            float d = distXZ(taxiPickup, taxiDrop);
            int pay = 20 + (int)(d * 0.08f) + std::max(0, (int)(60 - taxiTimer));
            w.addMoney(pay);
            taxiFares++;
            w.notify("FARE PAID $" + std::to_string(pay));
            w.sound(SoundType::Cash, v->pos, 0.8f);
            taxiStage = 0; taxiTimer = 0;
            int n = w.city.randomRoadNodeNear(v->pos, 150, 380, w.rng);
            taxiPickup = n >= 0 ? w.city.nodes[n].pos + Vec3(14, 0, 14) : v->pos + Vec3(100, 0, 0);
            taxiPickup.y = City::LAND_Y;
            taxiPed = w.spawnPed(PedType::Tourist, taxiPickup, 0);
            if (taxiPed >= 0) { w.peds[taxiPed].persistent = true; w.peds[taxiPed].state = PedState::Idle; w.peds[taxiPed].stateTimer = 1e9f; }
        }
    }
}

}  // namespace tw
