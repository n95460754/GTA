#include "SaveGame.h"
#include "World.h"
#include <fstream>
#include <sstream>
#include <map>
#include <cstdio>

namespace tw {

static std::string v3(const Vec3& v) { std::ostringstream o; o << v.x << "," << v.y << "," << v.z; return o.str(); }
static Vec3 parseV3(const std::string& s) { Vec3 v; std::sscanf(s.c_str(), "%f,%f,%f", &v.x, &v.y, &v.z); return v; }

bool saveGame(const World& w, const std::string& path) {
    std::ofstream f(path);
    if (!f) return false;
    const Player& p = w.player;
    f << "version=" << kSaveVersion << "\n";
    f << "seed=" << w.city.seed << "\n";
    f << "money=" << p.money << "\n";
    f << "health=" << p.health << "\narmor=" << p.armor << "\nammo=" << p.ammo << "\n";
    f << "pos=" << v3(p.vehicle >= 0 ? w.vehicles[p.vehicle].pos : p.pos) << "\n";
    f << "yaw=" << p.yaw << "\n";
    f << "in_penthouse=" << (p.inPenthouse ? 1 : 0) << "\n";
    f << "owns_penthouse=" << (p.ownsPenthouse ? 1 : 0) << "\n";
    f << "outfit_index=" << p.outfitIndex << "\n";
    f << "shirt=" << v3(p.outfit.shirt) << "\npants=" << v3(p.outfit.pants) << "\n";
    f << "hat=" << (p.outfit.hat ? 1 : 0) << "\nsunglasses=" << (p.outfit.sunglasses ? 1 : 0) << "\n";
    f << "hours=" << w.env.hours << "\nday=" << w.env.day << "\nweather=" << (int)w.env.target << "\n";
    f << "radio=" << w.radioStation << "\n";
    std::string done;
    for (size_t i = 0; i < w.missions.completed.size(); i++) done += w.missions.completed[i] ? '1' : '0';
    f << "missions=" << done << "\n";
    f << "best_sprint=" << w.missions.bestSprint << "\n";
    f << "taxi_fares=" << w.missions.taxiFares << "\n";
    return (bool)f;
}

bool loadGame(World& w, const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    std::map<std::string, std::string> kv;
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq != std::string::npos) kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    if (kv["version"].empty() || std::stoi(kv["version"]) > kSaveVersion) return false;
    auto num = [&](const char* k, float def) { auto it = kv.find(k); return it == kv.end() || it->second.empty() ? def : std::stof(it->second); };
    Player& p = w.player;
    if (p.vehicle >= 0) { w.vehicles[p.vehicle].driver = Driver::None; p.vehicle = -1; }
    w.missions.abort(w);
    clearWanted(w);
    p.money = (int)num("money", 750);
    p.health = num("health", 100); p.armor = num("armor", 0); p.ammo = (int)num("ammo", 48);
    p.pos = parseV3(kv["pos"]);
    p.vel = Vec3();
    p.yaw = num("yaw", 0); p.camYaw = p.yaw;
    p.inPenthouse = num("in_penthouse", 0) != 0;
    p.ownsPenthouse = num("owns_penthouse", 0) != 0;
    p.outfitIndex = (int)num("outfit_index", 0);
    if (kv.count("shirt")) p.outfit.shirt = parseV3(kv["shirt"]);
    if (kv.count("pants")) p.outfit.pants = parseV3(kv["pants"]);
    p.outfit.hat = num("hat", 0) != 0;
    p.outfit.sunglasses = num("sunglasses", 0) != 0;
    p.life = LifeState::Alive;
    w.env.hours = num("hours", 9); w.env.day = (int)num("day", 1);
    w.env.setWeather((Weather)std::max(0, std::min(4, (int)num("weather", 0))), true);
    w.radioStation = (int)num("radio", 1);
    std::string done = kv["missions"];
    for (size_t i = 0; i < w.missions.completed.size() && i < done.size(); i++) w.missions.completed[i] = done[i] == '1';
    w.missions.bestSprint = num("best_sprint", 0);
    w.missions.taxiFares = (int)num("taxi_fares", 0);
    // Clear the ambient population so the world re-spawns around the loaded position.
    for (Vehicle& v : w.vehicles) if (!v.persistent) v.active = false;
    for (Ped& pd : w.peds) pd.active = false;
    return true;
}

}  // namespace tw
